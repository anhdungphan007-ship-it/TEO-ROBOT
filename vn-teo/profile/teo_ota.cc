#include "teo_ota.h"
#include "application.h"
#include "audio_codec.h"
#include "board.h"
#include "display.h"
#include "mcp_server.h"
#include "settings.h"
#include "teo_audio.h"
#include "teo_boot_hash.h"
#include "teo_motor.h"
#include "teo_motor_policy.h"
#include "teo_ota_policy.h"
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <esp_app_desc.h>
#include <esp_crt_bundle.h>
#include <esp_flash.h>
#include <esp_heap_caps.h>
#include <esp_http_client.h>
#include <esp_log.h>
#include <esp_ota_ops.h>
#include <esp_psram.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <map>
#include <mbedtls/base64.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <wifi_station.h>
extern const char teo_ota_pub_start[] asm("_binary_teo_ota_public_pem_start");
namespace {
std::atomic<bool> busy{false}, check_now{true}, install_now{false},
    auto_install{false};
std::atomic<int64_t> power_until{0}, last_stt{0};
std::atomic<int> boot_verified{-1};
std::atomic<bool> source_configured{false};
std::mutex mu;
std::string state = "Chưa kiểm tra", base, key, channel = "testing";
int progress = 0;
constexpr const char *layout =
    "11df2f64ac8d251499510ec2339635e37d7496d74a0abdd467f71dbca6921d0a";
std::string Hex(const uint8_t *data, size_t n) {
  std::string out;
  out.reserve(n * 2);
  char b[3];
  for (size_t i = 0; i < n; i++) {
    snprintf(b, 3, "%02x", data[i]);
    out += b;
  }
  return out;
}
void State(const std::string &s, int p = -1) {
  std::lock_guard<std::mutex> lock(mu);
  state = s;
  if (p >= 0)
    progress = p;
  Application::GetInstance().Schedule([s]() {
    Board::GetInstance().GetDisplay()->SetChatMessage("system", s.c_str());
  });
  ESP_LOGI("TeoOTA", "%s (%d%%)", s.c_str(), progress);
}
std::string ReadState() {
  std::lock_guard<std::mutex> lock(mu);
  return state;
}
struct Http {
  esp_http_client_handle_t h = nullptr;
  Http(const std::string &url, const std::string &cap) {
    esp_http_client_config_t c = {};
    c.url = url.c_str();
    c.crt_bundle_attach = esp_crt_bundle_attach;
    c.timeout_ms = 10000;
    c.disable_auto_redirect = true;
    c.buffer_size = 2048;
    h = esp_http_client_init(&c);
    if (!h)
      throw std::runtime_error("Không tạo được HTTPS");
    if (!cap.empty())
      esp_http_client_set_header(h, "X-TEO-OTA-Key", cap.c_str());
    if (esp_http_client_open(h, 0) != ESP_OK) {
      esp_http_client_cleanup(h);
      h = nullptr;
      throw std::runtime_error("Không mở được HTTPS");
    }
    esp_http_client_fetch_headers(h);
    if (esp_http_client_get_status_code(h) != 200) {
      esp_http_client_close(h);
      esp_http_client_cleanup(h);
      h = nullptr;
      throw std::runtime_error("Nguồn OTA trả lỗi HTTP");
    }
  }
  ~Http() {
    if (h) {
      esp_http_client_close(h);
      esp_http_client_cleanup(h);
    }
  }
  int Read(char *b, int n) { return esp_http_client_read(h, b, n); }
};
std::string Text(const std::string &url) {
  Http h(url, key);
  std::string s;
  std::array<char, 1024> b;
  for (;;) {
    int n = h.Read(b.data(), b.size());
    if (n < 0)
      throw std::runtime_error("Mất kết nối manifest");
    if (!n)
      break;
    if (s.size() + n > 16384)
      throw std::runtime_error("Manifest quá lớn");
    s.append(b.data(), n);
  }
  return s;
}
std::map<std::string, std::string> Verify(const std::string &text) {
  std::unique_ptr<cJSON, decltype(&cJSON_Delete)> j(cJSON_Parse(text.c_str()),
                                                    cJSON_Delete);
  if (!j || !cJSON_IsObject(j.get()))
    throw std::runtime_error("Manifest JSON không hợp lệ");
  std::map<std::string, std::string> m;
  for (auto &f : teo_ota::Fields()) {
    int matches = 0;
    for (auto item = j->child; item; item = item->next)
      if (item->string && f == item->string)
        matches++;
    if (matches != 1) {
      throw std::runtime_error("Manifest thiếu hoặc trùng trường");
    }
    auto item = cJSON_GetObjectItemCaseSensitive(j.get(), f.c_str());
    if (f == "size" || f == "assets_size" || f == "flash_bytes" ||
        f == "psram_bytes") {
      if (!cJSON_IsNumber(item) || item->valuedouble < 1 ||
          item->valuedouble > 16777216 ||
          item->valuedouble != static_cast<int64_t>(item->valuedouble))
        throw std::runtime_error("Số manifest không hợp lệ");
      m[f] = std::to_string(static_cast<int64_t>(item->valuedouble));
    } else if (f == "deploy") {
      if (!cJSON_IsBool(item))
        throw std::runtime_error("deploy không hợp lệ");
      m[f] = cJSON_IsTrue(item) ? "true" : "false";
    } else {
      if (!cJSON_IsString(item) || !item->valuestring)
        throw std::runtime_error("Trường manifest không hợp lệ");
      m[f] = item->valuestring;
    }
  }
  auto sig = cJSON_GetObjectItemCaseSensitive(j.get(), "signature");
  if (!cJSON_IsString(sig))
    throw std::runtime_error("Thiếu chữ ký");
  auto canonical = teo_ota::Canonical(m);
  if (canonical.empty())
    throw std::runtime_error("Canonical không hợp lệ");
  std::array<uint8_t, 512> signature{};
  size_t siglen = 0;
  if (mbedtls_base64_decode(signature.data(), signature.size(), &siglen,
                            reinterpret_cast<const uint8_t *>(sig->valuestring),
                            strlen(sig->valuestring)) != 0 ||
      siglen != 256)
    throw std::runtime_error("Chữ ký không hợp lệ");
  uint8_t hash[32];
  mbedtls_sha256(reinterpret_cast<const uint8_t *>(canonical.data()),
                 canonical.size(), hash, 0);
  mbedtls_pk_context pk;
  mbedtls_pk_init(&pk);
  int result = mbedtls_pk_parse_public_key(
      &pk, reinterpret_cast<const uint8_t *>(teo_ota_pub_start),
      strlen(teo_ota_pub_start) + 1);
  if (!result && mbedtls_pk_get_bitlen(&pk) == 2048)
    result = mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, hash, sizeof(hash),
                               signature.data(), siglen);
  else
    result = -1;
  mbedtls_pk_free(&pk);
  if (result)
    throw std::runtime_error("Xác minh chữ ký thất bại");
  return m;
}
std::string FlashHash(uint32_t offset, size_t len) {
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  std::array<uint8_t, 1024> b;
  bool ok = true;
  for (size_t done = 0; done < len;) {
    size_t n = std::min(b.size(), len - done);
    if (esp_flash_read(esp_flash_default_chip, b.data(), offset + done, n) !=
        ESP_OK) {
      ok = false;
      break;
    }
    mbedtls_sha256_update(&sha, b.data(), n);
    done += n;
  }
  uint8_t digest[32];
  mbedtls_sha256_finish(&sha, digest);
  mbedtls_sha256_free(&sha);
  return ok ? Hex(digest, 32) : "";
}
bool Layout() {
  auto a = esp_partition_find_first(ESP_PARTITION_TYPE_APP,
                                    ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
  auto b = esp_partition_find_first(ESP_PARTITION_TYPE_APP,
                                    ESP_PARTITION_SUBTYPE_APP_OTA_1, nullptr);
  uint32_t flash_size = 0;
  return esp_flash_get_size(esp_flash_default_chip, &flash_size) == ESP_OK &&
         flash_size == 16777216 && esp_psram_get_size() == 8388608 && a && b &&
         a->address == 0x20000 && b->address == 0x620000 &&
         a->size == 0x400000 && b->size == 0x400000 &&
         FlashHash(0x8000, 3072) == layout &&
         FlashHash(0xa20000, 322459) ==
             "45e97ec886ceedde7666dd1c266f5417feef63083c7273852f02592253e84e2d";
}
bool Boot() {
  return TEO_BOOT_BYTES > 0 && FlashHash(0, TEO_BOOT_BYTES) == TEO_BOOT_SHA;
}
bool Quiet() {
  auto &app = Application::GetInstance();
  auto state = app.GetDeviceState();
  return esp_timer_get_time() - last_stt.load() > 5000000 &&
         esp_timer_get_time() - TeoAudio::LastOutput() > 1500000 &&
         TeoMotor::Idle() && !TeoAudio::Busy() &&
         (state == kDeviceStateIdle || state == kDeviceStateListening) &&
         !app.IsVoiceDetected() && app.GetAudioService().IsIdle();
}
void Install(const std::map<std::string, std::string> &m) {
  if (!Layout() || !Boot())
    throw std::runtime_error(
        "Cần nạp USB bootloader rollback đúng bản, giữ partition/NVS");
  if (esp_timer_get_time() > power_until)
    throw std::runtime_error(
        "Cần nói: xác nhận nguồn ổn định. Không có cảm biến đo pin");
  if (!Quiet())
    throw std::runtime_error("Chờ kết thúc hội thoại/âm thanh");
  if (!TeoMotor::BeginMaintenance(3)) {
    throw std::runtime_error("Đang bận bảo trì");
  }
  busy = true;
  Application::GetInstance().Schedule(
      []() { Application::GetInstance().PauseForMaintenance(); });
  for (int i = 0; i < 100 && Application::GetInstance().GetDeviceState() !=
                                 kDeviceStateIdle;
       i++)
    vTaskDelay(pdMS_TO_TICKS(20));
  if (Application::GetInstance().GetDeviceState() != kDeviceStateIdle)
    throw std::runtime_error("Không vào được trạng thái dừng hội thoại");
  const auto part = esp_ota_get_next_update_partition(nullptr);
  const auto running = esp_ota_get_running_partition();
  size_t expected = std::stoul(m.at("size"));
  if (!part || part == running || expected > part->size ||
      expected < sizeof(esp_app_desc_t) + 32)
    throw std::runtime_error("Slot OTA không phù hợp");
  auto prefix = std::string("https://github.com/anhdungphan007-ship-it/"
                            "TEO-ROBOT/releases/download/") +
                m.at("release") + "/";
  if (m.at("url").rfind(prefix, 0) != 0) {
    throw std::runtime_error("URL firmware ngoài repo đã ký");
  }
  auto file = m.at("url").substr(prefix.size());
  if (file.find_first_of("/?#") != std::string::npos ||
      file != "teo-xiaozhi-vn-" + m.at("version") + "-app.bin")
    throw std::runtime_error("Tên firmware không hợp lệ");
  Http http(base + "/assets/" + m.at("release") + "/" + file, key);
  esp_ota_handle_t handle = 0;
  if (esp_ota_begin(part, expected, &handle) != ESP_OK)
    throw std::runtime_error("Không mở được slot OTA");
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  std::array<char, 2048> b;
  size_t received = 0;
  teo_ota::Transfer transfer(expected);
  bool ok = true;
  int last = -1;
  while (received < expected) {
    int n = http.Read(b.data(), std::min(b.size(), expected - received));
    if (n <= 0 || !transfer.Add(n) ||
        esp_ota_write(handle, b.data(), n) != ESP_OK) {
      ok = false;
      break;
    }
    mbedtls_sha256_update(&sha, reinterpret_cast<uint8_t *>(b.data()), n);
    received += n;
    int percent = 100 * received / expected;
    if (percent / 5 != last) {
      last = percent / 5;
      State("Đang tải firmware", percent);
    }
  }
  char extra;
  int trailing = ok ? http.Read(&extra, 1) : -1;
  uint8_t hash[32];
  mbedtls_sha256_finish(&sha, hash);
  mbedtls_sha256_free(&sha);
  if (!ok || !transfer.Done(Hex(hash, 32) == m.at("sha256"), trailing == 0)) {
    esp_ota_abort(handle);
    throw std::runtime_error(
        "Tải bị gián đoạn hoặc sai SHA256/kích thước; giữ app đang chạy");
  }
  if (esp_ota_end(handle) != ESP_OK)
    throw std::runtime_error("Image ESP32 không hợp lệ");
  esp_app_desc_t desc = {};
  if (esp_ota_get_partition_description(part, &desc) != ESP_OK ||
      m.at("version") != desc.version || m.at("project") != desc.project_name)
    throw std::runtime_error("Image không khớp phiên bản/project đã ký");
  if (esp_ota_set_boot_partition(part) != ESP_OK) {
    throw std::runtime_error("Không chọn được app mới");
  }
  State("Đã xác minh, khởi động lại", 100);
  vTaskDelay(pdMS_TO_TICKS(500));
  esp_restart();
}
void Console(void *) {
  char line[512];
  for (;;) {
    if (!fgets(line, sizeof(line), stdin)) {
      clearerr(stdin);
      vTaskDelay(pdMS_TO_TICKS(250));
      continue;
    }
    if (!strcmp(line, "TEO_MIC_TEST\n") || !strcmp(line, "TEO_MIC_TEST\r\n")) {
      Application::GetInstance().Schedule([]() {
        try {
          TeoAudio::AuthorizeSerialTest(1);
          TeoAudio::StartCapture(5);
          ESP_LOGI(
              "TeoAudio",
              "WAV test đã yêu cầu qua Serial; đọc khóa tải ở dòng tiếp theo");
        } catch (const std::exception &e) {
          ESP_LOGE("TeoAudio", "%s", e.what());
        }
      });
      continue;
    }
    int hz = 0;
    if (sscanf(line, "TEO_DAC_TEST %d", &hz) == 1 &&
        (hz == 440 || hz == 1000)) {
      Application::GetInstance().Schedule([hz]() {
        try {
          TeoAudio::AuthorizeSerialTest(2);
          TeoAudio::StartTone(hz);
        } catch (const std::exception &e) {
          ESP_LOGE("TeoAudio", "%s", e.what());
        }
      });
      continue;
    }
    constexpr const char *prefix = "TEO_OTA_CONFIG ";
    if (strncmp(line, prefix, strlen(prefix)))
      continue;
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> j(
        cJSON_Parse(line + strlen(prefix)), cJSON_Delete);
    if (!j)
      continue;
    auto url = cJSON_GetObjectItemCaseSensitive(j.get(), "relay_url");
    auto cap = cJSON_GetObjectItemCaseSensitive(j.get(), "relay_key");
    if (!cJSON_IsString(url) || !cJSON_IsString(cap)) {
      continue;
    }
    std::string u = url->valuestring, k = cap->valuestring;
    while (!u.empty() && u.back() == '/')
      u.pop_back();
    if (!teo_ota::Https(u) || k.size() < 16 || k.size() > 128 ||
        k.find_first_of("\r\n") != std::string::npos)
      continue;
    Settings s("teo_ota_v111", true);
    s.SetString("relay_url", u);
    s.SetString("relay_key", k);
    check_now = true;
    ESP_LOGI("TeoOTA", "Đã lưu cấu hình relay; không in khóa đọc");
    memset(line, 0, sizeof(line));
  }
}
void Worker(void *) {
  const auto boot_at = esp_timer_get_time();
  boot_verified = Boot() ? 1 : 0;
  ESP_LOGI("TeoOTA", "Rollback bootloader hash match=%d", boot_verified.load());
  int64_t next = 0;
  bool health_done = false;
  std::map<std::string, std::string> candidate;
  for (;;) {
    TeoAudio::Tick();
    auto now = esp_timer_get_time();
    if (!health_done && now - boot_at > 60000000) {
      esp_ota_img_states_t image_state = ESP_OTA_IMG_UNDEFINED;
      auto running = esp_ota_get_running_partition();
      if (esp_ota_get_state_partition(running, &image_state) == ESP_OK &&
          image_state == ESP_OTA_IMG_PENDING_VERIFY) {
        bool healthy =
            Layout() && Boot() && Board::GetInstance().GetDisplay() &&
            Board::GetInstance().GetAudioCodec() &&
            heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) >
                20000;
        if (healthy) {
          if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
            State("Firmware qua kiểm tra sức khỏe khởi động");
            health_done = true;
          }
        } else if (now - boot_at > 120000000) {
          TeoMotor::BeginMaintenance(3);
          esp_ota_mark_app_invalid_rollback_and_reboot();
        }
      } else
        health_done = true;
    }
    try {
      if (check_now.exchange(false) || now >= next) {
        next = now + 1800000000LL;
        Settings s("teo_ota_v111", false);
        base = s.GetString("relay_url", "");
        key = s.GetString("relay_key", "");
        channel = s.GetString("channel", "testing");
        source_configured = teo_ota::Https(base) && !key.empty();
        if (channel != "testing" && channel != "stable")
          channel = "testing";
        if (!teo_ota::Https(base) || key.empty()) {
          State("Repo Private: chưa cấu hình relay HTTPS và khóa đọc thiết bị");
          candidate.clear();
        } else if (WifiStation::GetInstance().IsConnected() &&
                   !TeoAudio::Busy()) {
          State("Đang kiểm tra cập nhật", 0);
          auto m = Verify(Text(base + "/native/" + channel + "/manifest.json"));
          if (!teo_ota::Compatible(m, esp_app_get_description()->version,
                                   channel)) {
            candidate.clear();
            State("Không có bản mới phù hợp hoặc manifest không tương thích");
          } else {
            candidate = std::move(m);
            State("Có firmware mới: " + candidate.at("version"));
          }
        } else
          State("Chờ Wi-Fi hoặc chờ kết thúc kiểm thử âm thanh");
      }
      if ((install_now.load() || auto_install.load()) && !candidate.empty()) {
        if (!Quiet()) {
          if (install_now.load())
            State("Chờ kết thúc hội thoại để cập nhật");
        } else if (now > power_until) {
          State("Cần xác nhận nguồn ổn định trước khi cài; không đo phần trăm "
                "pin");
          install_now = false;
        } else {
          install_now = false;
          Install(candidate);
        }
      } else if (install_now.exchange(false))
        State("Chưa có bản mới đã xác minh để cài");
    } catch (const std::exception &e) {
      State(e.what());
      busy = false;
      TeoMotor::EndMaintenance(3);
      install_now = false;
      candidate.clear();
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}
} // namespace
namespace TeoOta {
bool Busy() { return busy.load(); }
std::string Screen() {
  std::lock_guard<std::mutex> lock(mu);
  return state + " " + std::to_string(progress) + "%";
}
std::string Status() {
  return std::string("Phiên bản ") + esp_app_get_description()->version + "; " +
         ReadState() + "; tự cài: " + (auto_install ? "bật" : "tắt") +
         "; bootloader rollback: " +
         (boot_verified.load() == 1   ? "đã khớp"
          : boot_verified.load() == 0 ? "chưa khớp"
                                      : "đang kiểm tra") +
         (source_configured ? "; relay đã cấu hình"
                            : "; nguồn Private chưa cấu hình") +
         ".";
}
void ObserveStt(const std::string &text) {
  last_stt = esp_timer_get_time();
  TeoAudio::ObserveStt(text);
  auto s = teo::Normalize(text);
  if (s == "xác nhận nguồn ổn định" || s == "nguồn điện ổn định")
    power_until = esp_timer_get_time() + 120000000;
}
void RequestCheck() { check_now = true; }
void RequestInstall() {
  install_now = true;
  check_now = true;
}
void Init() {
  xTaskCreate(Console, "teo_ota_provision", 4096, nullptr, 2, nullptr);
  Settings s("teo_ota_v111", false);
  auto_install = s.GetInt("auto_install", 0) != 0;
  if (xTaskCreate(Worker, "teo_signed_ota", 10240, nullptr, 3, nullptr) !=
      pdPASS)
    State("Không tạo được task OTA; không tự cài");
}
void RegisterTools() {
  auto &m = McpServer::GetInstance();
  m.AddTool("self.ota.status",
            "Đọc phiên bản, trạng thái kiểm tra/cài OTA thực. Không tự nói cập "
            "nhật thành công khi chưa reboot và xác minh.",
            PropertyList(),
            [](const PropertyList &) -> ReturnValue { return Status(); });
  m.AddTool("self.ota.check",
            "Kiểm tra bản cập nhật phần mềm qua relay HTTPS riêng. Kết quả bất "
            "đồng bộ, gọi status để đọc kết quả thực.",
            PropertyList(), [](const PropertyList &) -> ReturnValue {
              RequestCheck();
              return std::string("Đã yêu cầu kiểm tra; chưa có kết quả. ") +
                     Status();
            });
  m.AddTool("self.ota.install",
            "Chỉ khi người dùng yêu cầu cập nhật. Cần bản mới có chữ ký, không "
            "đang hội thoại, motor dừng và người dùng nói xác nhận nguồn ổn "
            "định trong2phút. Không có đo pin.",
            PropertyList(), [](const PropertyList &) -> ReturnValue {
              RequestInstall();
              return std::string("Đã yêu cầu cập nhật; chưa cài. Cần nói xác "
                                 "nhận nguồn ổn định rồi kiểm tra trạng thái.");
            });
  m.AddTool("self.ota.auto_install",
            "Bật/tắt tự cài bản mới theo yêu cầu người dùng; kiểm tra định kỳ "
            "vẫn chạy. Cần nguồn đã xác nhận mỗi lần cài.",
            PropertyList({Property("enabled", kPropertyTypeBoolean)}),
            [](const PropertyList &p) -> ReturnValue {
              auto_install = p["enabled"].value<bool>();
              Settings s("teo_ota_v111", true);
              s.SetInt("auto_install", auto_install ? 1 : 0);
              return Status();
            });
  m.AddTool("self.ota.channel",
            "Đổi kênh cập nhật Stable/Testing theo yêu cầu. Stable không nhận "
            "prerelease.",
            PropertyList({Property("channel", kPropertyTypeString)}),
            [](const PropertyList &p) -> ReturnValue {
              auto c = p["channel"].value<std::string>();
              if (c != "stable" && c != "testing")
                throw std::runtime_error("Chỉ stable hoặc testing");
              Settings s("teo_ota_v111", true);
              s.SetString("channel", c);
              RequestCheck();
              return std::string("Đã lưu kênh ") + c;
            });
}
} // namespace TeoOta
