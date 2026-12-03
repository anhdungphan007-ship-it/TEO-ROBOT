#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "mbedtls/pk.h"
#include "mbedtls/sha256.h"
#include "teo.hpp"
#include "vehicle_service.hpp"
#include "auto_ota.hpp"
#include <cstring>
#include <vector>
extern const unsigned char ota_key_start[] asm("_binary_ota_public_pem_start");
extern const unsigned char ota_key_end[] asm("_binary_ota_public_pem_end");
static bool header(httpd_req_t *r, const char *name, std::string &out,
                   size_t max) {
  std::vector<char> b(max + 1);
  if (httpd_req_get_hdr_value_str(r, name, b.data(), b.size()) != ESP_OK)
    return false;
  out = b.data();
  return true;
}
static bool unhex(const std::string &s, unsigned char *out, size_t n) {
  if (s.size() != n * 2)
    return false;
  for (size_t i = 0; i < n; i++) {
    auto digit = [](char c) -> int {
      if (c >= '0' && c <= '9')
        return c - '0';
      if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
      return -1;
    };
    int a = digit(s[2 * i]), b = digit(s[2 * i + 1]);
    if (a < 0 || b < 0)
      return false;
    out[i] = (a << 4) | b;
  }
  return true;
}
static void restart_cb(void *) { esp_restart(); }
esp_err_t ota_upload(httpd_req_t *r) {
  if (!authorize(r))
    return ESP_OK;
  if(!auto_ota_power_confirmed())return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Chưa xác nhận nguồn ổn định; vào Dashboard mục Auto OTA để xác nhận");
  if(!auto_ota_layout_ok()||!vehicle_acquire_safe_ota())return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Cần motor đã khóa/dừng, phân vùng/Flash/PSRAM đúng và không có OTA khác");
  auto_ota_manual_progress(0);
  const bool vehicle_stopped=true;
  struct VehicleUpdateGuard { bool reboot_pending=false; ~VehicleUpdateGuard(){ if(!reboot_pending){auto_ota_manual_progress(-1);vehicle_end_ota();} } } update_guard;
  xSemaphoreTake(state_mutex, portMAX_DELAY);
  bool moving = !vehicle_stopped || robot.motor.left || robot.motor.right;
  for (const auto& w:lab.wheels) moving = moving || w.pwm;
  lab.stop("ota_stopped");
  robot.stop();
  xSemaphoreGive(state_mutex);
  if (moving)
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST,
                               "Dừng mô phỏng/robot trước OTA");
  const auto *partition = esp_ota_get_next_update_partition(nullptr);
  esp_ota_img_states_t current;
  if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &current) ==
          ESP_OK &&
      current == ESP_OTA_IMG_PENDING_VERIFY)
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST,
                               "Chờ kiểm tra khởi động 60 giây trước OTA");
  if (!partition || r->content_len < 1024 ||
      size_t(r->content_len) > partition->size)
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST,
                               "Firmware vượt phân vùng hoặc quá nhỏ");
  std::string board, version, sha, sig;
  if (!header(r, "X-Board", board, 40) || board != "esp32s3-n16r8" ||
      !header(r, "X-Version", version, 31) || version.empty() ||
      version.find_first_not_of("0123456789.-abcdefghijklmnopqrstuvwxyz") != std::string::npos ||
      !header(r, "X-SHA256", sha, 64) || !header(r, "X-Signature", sig, 512))
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST,
                               "Thiếu manifest hoặc sai loại board");
  unsigned char expected[32], signature[256], digest[32];
  if (!unhex(sha, expected, 32) || !unhex(sig, signature, 256))
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST,
                               "SHA256/chữ ký không hợp lệ");
  std::string manifest =
      board + "|" + version + "|" + std::to_string(r->content_len) + "|" + sha;
  mbedtls_sha256((const unsigned char *)manifest.data(), manifest.size(),
                 digest, 0);
  mbedtls_pk_context key;
  mbedtls_pk_init(&key);
  int result = mbedtls_pk_parse_public_key(&key, ota_key_start,
                                           ota_key_end - ota_key_start);
  if (!result)
    result =
        mbedtls_pk_verify(&key, MBEDTLS_MD_SHA256, digest, 32, signature, 256);
  mbedtls_pk_free(&key);
  if (result)
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST,
                               "Chữ ký firmware không đáng tin cậy");
  // Receive enough bytes for image + segment header + application descriptor
  // before erasing target.
  constexpr size_t prefix_size = sizeof(esp_image_header_t) +
                                 sizeof(esp_image_segment_header_t) +
                                 sizeof(esp_app_desc_t);
  unsigned char prefix[prefix_size];
  size_t got = 0;
  while (got < prefix_size) {
    int n = httpd_req_recv(r, (char *)prefix + got, prefix_size - got);
    if (n <= 0)
      return ESP_FAIL;
    got += n;
  }
  esp_image_header_t image;
  esp_app_desc_t app;
  memcpy(&image, prefix, sizeof(image));
  memcpy(&app, prefix + sizeof(image) + sizeof(esp_image_segment_header_t),
         sizeof(app));
  if (image.magic != ESP_IMAGE_HEADER_MAGIC ||
      image.chip_id != ESP_CHIP_ID_ESP32S3 ||
      app.magic_word != ESP_APP_DESC_MAGIC_WORD ||
      strncmp(app.project_name, "teo-robot-n16r8", sizeof(app.project_name)) ||
      strncmp(app.version, version.c_str(), sizeof(app.version)))
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST,
                               "Ảnh firmware không đúng Tèo N16R8");
  esp_ota_handle_t handle;
  esp_err_t error = esp_ota_begin(partition, r->content_len, &handle);
  if (error != ESP_OK)
    return httpd_resp_send_err(r, HTTPD_500_INTERNAL_SERVER_ERROR,
                               "Không mở được phân vùng OTA");
  mbedtls_sha256_context hash;
  mbedtls_sha256_init(&hash);
  mbedtls_sha256_starts(&hash, 0);
  mbedtls_sha256_update(&hash, prefix, got);
  error = esp_ota_write(handle, prefix, got);
  char buffer[4096];
  size_t total = got;
  while (error == ESP_OK && total < size_t(r->content_len)) {
    int n = httpd_req_recv(
        r, buffer, std::min(sizeof(buffer), size_t(r->content_len) - total));
    if (n <= 0) {
      error = ESP_FAIL;
      break;
    }
    mbedtls_sha256_update(&hash, (unsigned char *)buffer, n);
    error = esp_ota_write(handle, buffer, n);
    total += n;
    auto_ota_manual_progress(int(total*100/r->content_len));
  }
  mbedtls_sha256_finish(&hash, digest);
  mbedtls_sha256_free(&hash);
  if (error != ESP_OK || total != size_t(r->content_len) ||
      memcmp(digest, expected, 32)) {
    esp_ota_abort(handle);
    log_event("OTA bị hủy; phân vùng hiện tại được giữ");
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST,
                               "Tải thiếu hoặc SHA256 sai");
  }
  error = esp_ota_end(handle);
  if (error == ESP_OK)
    error = esp_ota_set_boot_partition(partition);
  if (error != ESP_OK)
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST,
                               "Ảnh firmware bị từ chối");
  log_event("OTA chữ ký/SHA256 hợp lệ; chuẩn bị khởi động lại");
  auto_ota_manual_progress(100);
  update_guard.reboot_pending=true; // Keep outputs locked until reset, including the restart delay.
  httpd_resp_sendstr(r, "OTA thành công; khởi động lại sau 2 giây");
  esp_timer_handle_t timer;
  esp_timer_create_args_t args{};
  args.callback = restart_cb;
  args.name = "ota_restart";
  if (esp_timer_create(&args, &timer) == ESP_OK)
    esp_timer_start_once(timer, 2000000);
  return ESP_OK;
}


