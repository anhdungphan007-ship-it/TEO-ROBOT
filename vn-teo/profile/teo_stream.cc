#include "teo_stream.h"
#include "teo_http_policy.h"
#include "teo_stream_policy.h"
#include <climits>
#include <cstring>
#include <deque>
#include <memory>
#include <esp_crt_bundle.h>
#include <esp_heap_caps.h>
#include <esp_http_client.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <sstream>
#include <stdexcept>
#include <strings.h>
namespace {
struct Http {
  esp_http_client_handle_t h = nullptr;
  char *current = nullptr, *location = nullptr;
  bool ok = false, header_error = false;
  int64_t deadline = INT64_MAX;
  teo_http::Bounds bounds;
  Http(const std::string &url, const std::string &) noexcept {
    current = static_cast<char *>(heap_caps_malloc(
        teo_http::MaxUrl + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    location = static_cast<char *>(heap_caps_malloc(
        teo_http::MaxUrl + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!current || !location || !teo_http::TxBytes(url.c_str())) {
      ESP_LOGW("TeoMediaHTTP", "HTTP PSRAM/URL allocation rejected");
      return;
    }
    memcpy(current, url.c_str(), url.size() + 1);
    for (int redirect = 0; redirect <= 4; redirect++) {
      if (esp_timer_get_time() > deadline)
        return;
      // Trusted hosts only; test policy also rejects CR/LF and userinfo hosts.
      if (!Allowed(current)) {
        ESP_LOGW("TeoMediaHTTP", "Untrusted HTTPS redirect");
        return;
      }
      size_t tx = teo_http::TxBytes(current);
      if (!tx)
        return;
      bounds = {};
      header_error = false;
      location[0] = 0;
      esp_http_client_config_t c = {};
      c.url = current;
      c.crt_bundle_attach = esp_crt_bundle_attach;
      c.timeout_ms = 8000;
      c.disable_auto_redirect = true;
      c.buffer_size = teo_http::RxBytes;
      c.buffer_size_tx = tx;
      c.user_data = this;
      c.event_handler = [](esp_http_client_event_t *e) noexcept -> esp_err_t {
        auto self = static_cast<Http *>(e->user_data);
        if (e->event_id == HTTP_EVENT_ON_HEADER && e->header_key &&
            e->header_value) {
          size_t key = strnlen(e->header_key, teo_http::MaxHeaders + 1),
                 value = strnlen(e->header_value, teo_http::MaxHeaders + 1);
          if (!self->bounds.Header(key, value)) {
            self->header_error = true;
            return ESP_FAIL;
          }
          if (!strcasecmp(e->header_key, "Location")) {
            if (value > teo_http::MaxUrl) {
              self->header_error = true;
              return ESP_FAIL;
            }
            memcpy(self->location, e->header_value, value + 1);
          }
        }
        return ESP_OK;
      };
      ESP_LOGI(
          "TeoMediaHTTP",
          "HTTP redirect=%d url_bytes=%u TX=%u RX=%u internal=%u largest=%u",
          redirect, unsigned(strlen(current)), unsigned(tx),
          unsigned(teo_http::RxBytes),
          unsigned(
              heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
          unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL |
                                                    MALLOC_CAP_8BIT)));
      h = esp_http_client_init(&c);
      if (!h)
        return;
      if (esp_http_client_set_header(h, "User-Agent", "TEO-public-OTA") !=
              ESP_OK ||
          esp_http_client_set_header(h, "Accept", "application/octet-stream") !=
              ESP_OK) {
        Close();
        return;
      }
      auto err = esp_http_client_open(h, 0);
      if (err != ESP_OK) {
        ESP_LOGW("TeoMediaHTTP", "HTTP open failed err=%s",
                 esp_err_to_name(err));
        Close();
        return;
      }
      auto len = esp_http_client_fetch_headers(h);
      int status = esp_http_client_get_status_code(h);
      if (len < 0 || header_error) {
        ESP_LOGW("TeoMediaHTTP", "HTTP headers rejected status=%d bytes=%u", status,
                 unsigned(bounds.headers));
        Close();
        return;
      }
      if (status == 200) {
        ok = true;
        return;
      }
      Close();
      if ((status == 301 || status == 302 || status == 303 || status == 307 ||
           status == 308) &&
          redirect < 4 && Allowed(location)) {
        memcpy(current, location, strlen(location) + 1);
        continue;
      }
      ESP_LOGW("TeoMediaHTTP", "HTTP status=%d or redirect limit; no reboot", status);
      return;
    }
  }
  static bool Allowed(const char *url) noexcept {
    return url && strncmp(url, "https://", 8) == 0 &&
           strlen(url) <= teo_http::MaxUrl && !strpbrk(url, "\r\n @");
  }
  void Close() noexcept {
    ok = false;
    if (h) {
      esp_http_client_close(h);
      esp_http_client_cleanup(h);
      h = nullptr;
    }
  }
  ~Http() {
    Close();
    heap_caps_free(current);
    heap_caps_free(location);
  }
  bool Ok() const noexcept { return ok; }
  bool Complete() const noexcept {
    return h && esp_http_client_is_complete_data_received(h);
  }
  int Read(char *b, int n) noexcept {
    return ok && esp_timer_get_time() <= deadline
               ? esp_http_client_read(h, b, n)
               : -1;
  }
};

std::string Resolve(const std::string &base, const std::string &child) {
  if (child.rfind("https://", 0) == 0)
    return child;
  if (child.empty() || child.find("://") != std::string::npos)
    throw std::runtime_error("HLS URL không hợp lệ");
  if (child[0] == '/')
    return base.substr(0, base.find('/', 8)) + child;
  return base.substr(0, base.rfind('/') + 1) + child;
}
} // namespace
namespace TeoStream {
std::string Text(const std::string &url, size_t limit) {
  Http h(url, "");
  if (!h.Ok())
    throw std::runtime_error("HTTPS/redirect nguồn âm thanh lỗi");
  std::string out;
  char b[1024];
  for (;;) {
    int n = h.Read(b, sizeof(b));
    if (n < 0)
      throw std::runtime_error("Mất mạng nguồn âm thanh");
    if (!n)
      break;
    if (out.size() + n > limit)
      throw std::runtime_error("Dữ liệu nguồn vượt giới hạn");
    out.append(b, n);
  }
  if (!h.Complete())
    throw std::runtime_error("HTTP body chưa hoàn tất");
  return out;
}
bool Bytes(const std::string &url,
           const std::function<bool(const uint8_t *, size_t)> &sink,
           const std::function<bool()> &active) {
  Http h(url, "");
  if (!h.Ok())
    throw std::runtime_error("Không mở được HTTPS media");
  uint8_t b[1024];
  while (active()) {
    int n = h.Read(reinterpret_cast<char *>(b), sizeof(b));
    if (n < 0)
      throw std::runtime_error("Mất mạng media");
    if (!n) {
      if (!h.Complete())
        throw std::runtime_error("Media bị cắt giữa chừng");
      return true;
    }
    if (!sink(b, n))
      return false;
  }
  return false;
}
bool Hls(const std::string &source,
         const std::function<bool(const uint8_t *, size_t)> &sink,
         const std::function<bool()> &active) {
  std::string url = source;
  std::deque<std::string> seen;
  teo_stream::TsAac demux;
  unsigned depth = 0;
  constexpr size_t read_size = 2048;
  std::unique_ptr<uint8_t, decltype(&heap_caps_free)> read_buffer(
      static_cast<uint8_t*>(heap_caps_malloc(read_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)),
      heap_caps_free);
  if (!read_buffer)
    throw std::runtime_error("Thiếu PSRAM cho bộ đệm HLS");
  while (active()) {
    auto list = Text(url, 16384);
    if (list.rfind("#EXTM3U", 0) != 0)
      throw std::runtime_error("Nguồn không phải HLS");
    if (list.find("#EXT-X-KEY:") != std::string::npos &&
        list.find("METHOD=NONE") == std::string::npos)
      throw std::runtime_error("HLS mã hóa không hỗ trợ");
    std::istringstream in(list);
    std::string line;
    bool nested = false, added = false;
    while (active() && std::getline(in, line)) {
      if (!line.empty() && line.back() == '\r')
        line.pop_back();
      if (line.empty() || line[0] == '#')
        continue;
      auto segment = Resolve(url, line);
      if (segment.find(".m3u8") != std::string::npos) {
        if (++depth > 3)
          throw std::runtime_error("HLS quá nhiều tầng");
        url = segment;
        nested = true;
        break;
      }
      if (std::find(seen.begin(), seen.end(), segment) != seen.end())
        continue;
      Http h(segment, "");
      if (!h.Ok())
        throw std::runtime_error("Không tải được đoạn HLS");
      teo_stream::Id3Aac adts;
      auto* b = read_buffer.get();
      bool first = true, ts = false;
      size_t total = 0;
      while (active()) {
        int n = h.Read(reinterpret_cast<char *>(b), read_size);
        if (n < 0)
          throw std::runtime_error("HLS bị mất mạng");
        if (!n)
          break;
        if ((total += n) > 2097152)
          throw std::runtime_error("Đoạn HLS quá lớn");
        if (first) {
          ts = b[0] == 0x47;
          first = false;
        }
        if (ts) {
          if (!demux.Feed(b, n, sink))
            return false;
        } else if (!adts.Feed(b, n, sink))
          return false;
      }
      if (active() && !h.Complete())
        throw std::runtime_error("Đoạn HLS bị cắt giữa chừng");
      seen.push_back(segment);
      if (seen.size() > 16)
        seen.pop_front();
      added = true;
    }
    if (nested)
      continue;
    if (list.find("#EXT-X-ENDLIST") != std::string::npos)
      return true;
    if (!added)
      vTaskDelay(pdMS_TO_TICKS(500));
  }
  return false;
}
} // namespace TeoStream
