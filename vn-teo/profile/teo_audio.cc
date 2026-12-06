#include "teo_audio.h"
#include "application.h"
#include "audio_codec.h"
#include "board.h"
#include "mcp_server.h"
#include "settings.h"
#include "teo_audio_policy.h"
#include "teo_motor.h"
#include "teo_ota.h"
#include <atomic>
#include <cmath>
#include <cstdio>
#include <esp_heap_caps.h>
#include <esp_http_server.h>
#include <esp_log.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <mutex>
#include <wifi_station.h>
namespace {
std::mutex mu;
std::atomic<int> gain{100};
std::atomic<bool> capture{false}, tone{false};
std::atomic<uint64_t> total{0}, tx_bytes{0};
std::atomic<unsigned> rx_errors{0}, tx_errors{0}, tx_gaps{0};
std::atomic<int64_t> last_tx{0}, test_until{0};
std::atomic<int> test_kind{0};
teo_audio::Meter meter;
double floor_rms = 0;
int64_t logged = 0, expires = 0;
uint8_t *wav = nullptr;
size_t capacity = 0, used = 0;
httpd_handle_t server = nullptr;
std::string ticket;
esp_err_t Download(httpd_req_t *req) {
  std::unique_lock<std::mutex> lock(mu);
  char key[80] = {};
  if (httpd_req_get_hdr_value_str(req, "X-TEO-Diagnostic", key, sizeof(key)) !=
          ESP_OK ||
      ticket != key || esp_timer_get_time() > expires || capture || !wav) {
    httpd_resp_send_err(req, HTTPD_403_FORBIDDEN, "WAV unavailable");
    return ESP_FAIL;
  }
  auto data = wav;
  auto length = 44 + used * 2;
  wav = nullptr;
  ticket.clear();
  used = capacity = 0;
  lock.unlock();
  httpd_resp_set_type(req, "audio/wav");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  auto result = httpd_resp_send(req, reinterpret_cast<char *>(data), length);
  heap_caps_free(data);
  return result;
}
void Serve() {
  if (server) {
    return;
  }
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 8089;
  config.ctrl_port = 32769;
  config.max_uri_handlers = 1;
  if (httpd_start(&server, &config) != ESP_OK) {
    ESP_LOGE("TeoAudio", "Diagnostic server failed");
    return;
  }
  httpd_uri_t uri = {};
  uri.uri = "/mic.wav";
  uri.method = HTTP_GET;
  uri.handler = Download;
  httpd_register_uri_handler(server, &uri);
}
void ToneTask(void *arg) {
  const int hz = static_cast<int>(reinterpret_cast<intptr_t>(arg));
  auto &app = Application::GetInstance();
  vTaskDelay(pdMS_TO_TICKS(1500));
  app.GetAudioService().ResetDecoder();
  auto codec = Board::GetInstance().GetAudioCodec();
  std::vector<int16_t> pcm(240);
  int rate = codec->output_sample_rate();
  codec->EnableOutput(true);
  const auto deadline = esp_timer_get_time() + 5000000;
  for (int start = 0; start < rate && esp_timer_get_time() < deadline;
       start += 240) {
    for (size_t i = 0; i < pcm.size(); i++) {
      double envelope = std::min(
          {1.0, double(start + i) / 240.0, double(rate - start - i) / 240.0});
      pcm[i] = static_cast<int16_t>(
          3000 * std::max(0.0, envelope) *
          std::sin(6.283185307179586 * hz * (start + i) / rate));
    }
    codec->OutputData(pcm);
  }
  tone = false;
  TeoMotor::EndMaintenance(2);
  vTaskDelete(nullptr);
}
} // namespace
namespace TeoAudio {
void ObserveStt(const std::string &text) {
  int kind = teo_audio::TestRequest(text);
  test_kind = kind;
  test_until = esp_timer_get_time() + 10000000;
}
void AuthorizeSerialTest(int kind) {
  test_kind = kind;
  test_until = esp_timer_get_time() + 10000000;
}
void Tick() {
  std::lock_guard<std::mutex> lock(mu);
  auto now = esp_timer_get_time();
  if (capture && now > expires) {
    capture = false;
    TeoMotor::EndMaintenance(1);
    if (used && wav) {
      teo_audio::WavHeader(wav, used);
      expires = now + 60000000;
    } else if (wav) {
      heap_caps_free(wav);
      wav = nullptr;
      ticket.clear();
    }
  }
  if (wav && !capture && now > expires) {
    heap_caps_free(wav);
    wav = nullptr;
    used = capacity = 0;
    ticket.clear();
  }
}
void Init() {
  Settings s("teo_audio_v111", false);
  gain = std::clamp<int>(s.GetInt("mic_gain100", 100), 25, 800);
}
int64_t LastOutput() { return last_tx.load(); }
bool Capturing() { return capture.load(); }
bool Busy() { return capture.load() || tone.load(); }
uint64_t Samples() { return total.load(); }
void RxError() { rx_errors++; }
void Output(size_t bytes, int error) {
  auto now = esp_timer_get_time();
  auto before = last_tx.exchange(now);
  if (before && now - before > 100000 &&
      Application::GetInstance().GetDeviceState() == kDeviceStateSpeaking)
    tx_gaps++;
  tx_bytes += bytes;
  if (error)
    tx_errors++;
}
void Input(int16_t *out, const int32_t *in, size_t n) {
  std::lock_guard<std::mutex> lock(mu);
  for (size_t i = 0; i < n; i++) {
    out[i] = teo_audio::Pcm32(in[i], gain.load());
    meter.Add(out[i]);
    if (capture && used < capacity) {
      wav[44 + used * 2] = static_cast<uint16_t>(out[i]) & 255;
      wav[45 + used * 2] = static_cast<uint16_t>(out[i]) >> 8;
      used++;
    }
  }
  total += n;
  if (capture && used >= capacity) {
    teo_audio::WavHeader(wav, used);
    expires = esp_timer_get_time() + 60000000;
    capture = false;
    TeoMotor::EndMaintenance(1);
  }
  auto now = esp_timer_get_time();
  if (now - logged >= 5000000) {
    double rms = meter.Rms();
    if (floor_rms == 0 || rms < floor_rms)
      floor_rms = rms;
    else if (!Application::GetInstance().IsVoiceDetected())
      floor_rms = .95 * floor_rms + .05 * rms;
    ESP_LOGI("TeoAudio",
             "MIC gain=%d/100 RMS=%.1f Peak=%d clip=%.3f%% noise_est=%.1f "
             "RXerr=%u TXerr=%u TXgap_est=%u TXbytes=%llu",
             gain.load(), rms, meter.peak, meter.Clip(), floor_rms,
             rx_errors.load(), tx_errors.load(), tx_gaps.load(),
             static_cast<unsigned long long>(tx_bytes.load()));
    meter = {};
    logged = now;
  }
  if (wav && !capture && now > expires) {
    heap_caps_free(wav);
    wav = nullptr;
    ticket.clear();
    used = capacity = 0;
  }
}
std::string Status() {
  std::lock_guard<std::mutex> lock(mu);
  char b[240];
  snprintf(
      b, sizeof(b),
      "MIC gain %.2fx; RMS %.1f; Peak %d; clipping %.3f%%; noise floor ước "
      "tính %.1f; RX lỗi %u; TX lỗi %u. Chưa đo packet loss/underrun vật lý.",
      gain.load() / 100.0, meter.Rms(), meter.peak, meter.Clip(), floor_rms,
      rx_errors.load(), tx_errors.load());
  return b;
}
void StartCapture(int seconds) {
  if (esp_timer_get_time() > test_until.load() || test_kind.exchange(0) != 1)
    throw std::runtime_error(
        "Cần yêu cầu kiểm tra micro mới qua giọng nói hoặc Serial");
  if (TeoOta::Busy() || Busy())
    throw std::runtime_error("Đang bận bảo trì");
  if (!TeoMotor::BeginMaintenance(1))
    throw std::runtime_error("Đang bận bảo trì");
  std::lock_guard<std::mutex> lock(mu);
  if (wav)
    heap_caps_free(wav);
  capacity = 16000 * std::clamp(seconds, 1, 5);
  used = 0;
  wav = static_cast<uint8_t *>(
      heap_caps_malloc(44 + capacity * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!wav) {
    capacity = 0;
    TeoMotor::EndMaintenance(1);
    throw std::runtime_error("Không đủ PSRAM");
  }
  char b[65];
  for (int i = 0; i < 8; i++)
    snprintf(b + 8 * i, 9, "%08lx", static_cast<unsigned long>(esp_random()));
  ticket = b;
  expires = esp_timer_get_time() + 15000000;
  Serve();
  capture = true;
  ESP_LOGI("TeoAudio", "WAV local port8089; header X-TEO-Diagnostic: %s",
           ticket.c_str());
}
void StartTone(int hz) {
  if (esp_timer_get_time() > test_until.load() || test_kind.exchange(0) != 2)
    throw std::runtime_error(
        "Cần yêu cầu kiểm tra loa mới qua giọng nói hoặc Serial");
  if (TeoOta::Busy() || Busy())
    throw std::runtime_error("Đang bận bảo trì");
  if (!TeoMotor::BeginMaintenance(2))
    throw std::runtime_error("Đang bận bảo trì");
  tone = true;
  if (xTaskCreate(ToneTask, "teo_tone", 4096,
                  reinterpret_cast<void *>(static_cast<intptr_t>(hz)), 3,
                  nullptr) != pdPASS) {
    tone = false;
    TeoMotor::EndMaintenance(2);
    throw std::runtime_error("Không tạo được task test DAC");
  }
}
void RegisterTools() {
  auto &m = McpServer::GetInstance();
  m.AddTool("self.audio.mic_status",
            "Đọc chẩn đoán MIC thực: RMS, peak, clipping, noise floor ước tính "
            "và lỗi RX/TX.",
            PropertyList(),
            [](const PropertyList &) -> ReturnValue { return Status(); });
  m.AddTool("self.audio.mic_gain",
            "Chỉ chỉnh gain MIC khi người dùng yêu cầu, dựa trên RMS/clipping; "
            "lưu NVS. 100 là 1x; không mặc định tăng gain.",
            PropertyList({Property("percent", kPropertyTypeInteger, 25, 800)}),
            [](const PropertyList &p) -> ReturnValue {
              int n = p["percent"].value<int>();
              gain = n;
              Settings s("teo_audio_v111", true);
              s.SetInt("mic_gain100", n);
              return Status();
            });
  m.AddTool("self.audio.mic_agc",
            "Bật/tắt AGC chỉ khi người dùng yêu cầu, lưu NVS; áp dụng sau lần "
            "khởi động tiếp theo, không mặc định bật khi chưa đo MIC.",
            PropertyList({Property("enabled", kPropertyTypeBoolean)}),
            [](const PropertyList &p) -> ReturnValue {
              Settings s("teo_audio_v111", true);
              s.SetInt("agc", p["enabled"].value<bool>() ? 1 : 0);
              return std::string("Đã lưu AGC; cần khởi động lại để áp dụng.");
            });
  m.AddTool("self.audio.test_mic",
            "Chỉ khi người dùng yêu cầu kiểm thử MIC/thu WAV. Thu 5 giây PCM16 "
            "mono16k, tạm dừng AI và khóa motor. Tệp tự hết hạn60giây, không "
            "tải lên máy chủ.",
            PropertyList(), [](const PropertyList &) -> ReturnValue {
              StartCapture(5);
              ESP_LOGI("TeoAudio",
                       "WAV local port8089; header X-TEO-Diagnostic: %s",
                       ticket.c_str());
              return std::string(
                  "Đang thu WAV 5 giây; khóa tải một lần ở Serial, không gửi "
                  "khóa hoặc WAV lên AI. Port8089/mic.wav, hết hạn60giây.");
            });
  m.AddTool(
      "self.audio.test_dac",
      "Chỉ khi người dùng yêu cầu test loa/DAC. Phát tone 440Hz hoặc1000Hz "
      "trong1giây, khóa motor, không đổi âm lượng đã lưu.",
      PropertyList({Property("hz", kPropertyTypeInteger, 440)}),
      [](const PropertyList &p) -> ReturnValue {
        int hz = p["hz"].value<int>();
        if (hz != 440 && hz != 1000)
          throw std::runtime_error("Chỉ hỗ trợ440 hoặc1000Hz");
        StartTone(hz);
        return std::string(
            "Đã lên lịch phát tone; chưa xác nhận loa thực sự phát tiếng.");
      });
}
} // namespace TeoAudio
