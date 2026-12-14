#include "teo_full.h"
#include "application.h"
#include "audio_codec.h"
#include "board.h"
#include "display.h"
#include "features/music/music.h"
#include "features/music/radio.h"
#include "mcp_server.h"
#include "teo_face.h"
#include "teo_full_policy.h"
#include "teo_motor.h"
#include "teo_motor_policy.h"
#include "teo_audio.h"
#include "teo_stream.h"
#include <algorithm>
#include <atomic>
#include <cJSON.h>
#include <cstring>
#include <cstdio>
#include <driver/gpio.h>
#include <driver/ledc.h>
#include <esp_crt_bundle.h>
#include <esp_heap_caps.h>
#include <esp_http_client.h>
#include <esp_log.h>
#include <esp_rom_sys.h>
#include <esp_timer.h>
#include <nvs.h>
#include <esp_ota_ops.h>
#include <memory>
#include <mutex>
#include <stdexcept>
namespace {
std::atomic<bool> first_pcm{false}, exclusive_media{false};
std::atomic<bool> button_down{false}, halted{false}, paused{false},
    speaking{false}, media{false}, guard{false}, sensor{false};
std::atomic<int> distance{-1}, angle{90};
std::atomic<int64_t> measured{0}, requested_at{0}, servo_at{0}, last_pcm{0};
std::atomic<uint32_t> rise{0}, pulse{0};
std::atomic<size_t> dac{0}, played{0};
std::mutex mu;
std::string action, value, message = "Chưa phát", title, query;
bool servo_ready = false, echo_ready = false;
std::atomic<bool> servo_fault{false};
std::atomic<int> requested_sector{-1}, direct_angle{-1};
std::atomic<uint64_t> sampled{0};
std::mutex servo_lock;
teo::ServoConfig calibration;

unsigned page = 1;
int64_t Now() { return esp_timer_get_time() / 1000; }
void Msg(const std::string &s) {
  std::lock_guard<std::mutex> lock(mu);
  message = s;
  ESP_LOGI("TeoFull", "%s", s.c_str());
}
void IRAM_ATTR Echo(void *) {
  auto now = esp_timer_get_time();
  if (gpio_get_level(GPIO_NUM_40))
    rise = now;
  else if (rise.load())
    pulse = now - rise.exchange(0);
}
bool Servo(int degrees) {
  std::lock_guard<std::mutex> lock(servo_lock);
  if (!servo_ready || halted || button_down || servo_fault) return false;
  degrees = std::clamp(degrees, calibration.low, calibration.high);
  const int duty = calibration.Pulse(degrees) * 16383 / 20000;
  sampled = 0;
  measured = 0;
  distance = -1;
  pulse = 0;
  rise = 0;
  servo_at = Now();
  if (ledc_set_duty_and_update(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_4, duty, 0) != ESP_OK) {
    servo_fault = true;
    return false;
  }
  angle = degrees;
  return true;
}
bool EnableSensor() {
  if (!echo_ready || (sensor == false && gpio_intr_enable(GPIO_NUM_40) != ESP_OK))
    return false;
  guard = sensor = true;
  return true;
}
bool LoadServo() {
  nvs_handle_t handle;
  if (nvs_open("teo_servo", NVS_READONLY, &handle) != ESP_OK) return false;
  auto value = calibration;
  size_t size = sizeof(value);
  const auto rc = nvs_get_blob(handle, "geometry", &value, &size);
  nvs_close(handle);
  if (rc != ESP_OK || size != sizeof(value) || !value.Valid()) return false;
  calibration = value;
  return true;
}
bool SaveServo(teo::ServoConfig value) {
  if (!value.Valid()) return false;
  nvs_handle_t handle;
  if (nvs_open("teo_servo", NVS_READWRITE, &handle) != ESP_OK) return false;
  auto rc = nvs_set_blob(handle, "geometry", &value, sizeof(value));
  if (rc == ESP_OK) rc = nvs_commit(handle);
  nvs_close(handle);
  if (rc != ESP_OK) return false;
  std::lock_guard<std::mutex> lock(servo_lock);
  calibration = value;
  return true;
}
void StopPlayers() {
  auto &app = Application::GetInstance();
  if (app.GetMusic())
    app.GetMusic()->StopStreaming();
  if (app.GetRadio())
    app.GetRadio()->Stop();
}
std::string Encode(const std::string &s) {
  static const char h[] = "0123456789ABCDEF";
  std::string out;
  for (unsigned char c : s) {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.')
      out += c;
    else {
      out += '%';
      out += h[c >> 4];
      out += h[c & 15];
    }
  }
  return out;
}
std::string Json(const std::string &u) { return TeoStream::Text(u, 65536); }
std::string Str(cJSON *j, const char *key) {
  auto v = cJSON_GetObjectItemCaseSensitive(j, key);
  if (cJSON_IsArray(v))
    v = cJSON_GetArrayItem(v, 0);
  return cJSON_IsString(v) ? v->valuestring : "";
}
void Control(void *) {
  for (;;) {
    std::string a, v;
    {
      std::lock_guard<std::mutex> lock(mu);
      a.swap(action);
      v.swap(value);
    }
    try {
      auto &app = Application::GetInstance();
      if (first_pcm.exchange(false) && media) {
        std::string current;
        {
          std::lock_guard<std::mutex> l(mu);
          current = title;
        }
        TeoFace::Text(current.c_str());
        TeoFace::State(TeoFace::Music);
        Msg("Đã xuất PCM tới I2S; chưa xác nhận âm thanh vật lý");
      }
      if (a == "music" || a == "next" || a == "url" ||
          a == "mp3_url") {
        if (halted) {
          ESP_LOGW("TeoFull", "Media rejected during emergency stop");
          continue;
        }
        auto available = [] {
          return heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        };
        const auto before = available();
        if (!exclusive_media.exchange(true)) {
          if (!TeoFull::PauseConversation()) {
            TeoFull::MediaFailure("Không tạm ngừng được hội thoại; media chưa phát");
            continue;
          }
        }
        const auto free = available();
        const auto largest = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        const auto psram = heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        ESP_LOGI("TeoFull", "Media internal before=%u after=%u largest=%u PSRAM=%u stack_min=%u",
                 unsigned(before), unsigned(free), unsigned(largest), unsigned(psram),
                 unsigned(uxTaskGetStackHighWaterMark(nullptr)));
        if (halted || free < 65536 ||
            largest < 16384 || psram < 262144) {
          TeoFull::MediaFailure(halted ? "Media dừng vì khóa an toàn" : "Media thiếu RAM sau khi dừng AI");
          continue;
        }
      }
      if (a == "stop" || a == "stop_error" || a == "stop_listen") {
        StopPlayers();
        app.GetAudioService().ClearMediaPcm();
        exclusive_media = false;
        if (a != "stop" && !halted)
          app.Schedule([]() { Application::GetInstance().StartListening(); });
        if (a == "stop")
          Msg("Đã dừng phát");
      } else if (a == "music" || a == "next") {
        StopPlayers();
        app.GetAudioService().ClearMediaPcm();
        if (a == "music") {
          query = v;
          page = 1;
        } else
          page++;
        media = true;
        paused = false;
        played = 0;
        requested_at = Now();
        {
          std::lock_guard<std::mutex> l(mu);
          title = query;
        }
        bool ok = app.GetMusic() && app.GetMusic()->Download(query, "");
        if (!ok) {
          TeoFull::MediaFailure("Tìm/tải MP3 không thành công; chưa phát PCM");
        }
      } else if (a == "url" || a == "mp3_url") {
        StopPlayers();
        app.GetAudioService().ClearMediaPcm();
        if (v.rfind("https://", 0) != 0) {
          TeoFull::MediaFailure("Chỉ cho phép HTTPS media");
          continue;
        }
        media = true;
        paused = false;
        played = 0;
        requested_at = Now();
        {
          std::lock_guard<std::mutex> l(mu);
          title = "URL audio";
        }
        bool mp3 = a == "mp3_url" || v.find(".mp3") != std::string::npos;
        bool ok =
            mp3 ? (app.GetMusic() && app.GetMusic()->StartStreaming(v))
                : (app.GetRadio() && app.GetRadio()->PlayUrl(v, "URL AAC"));
        if (!ok) {
          TeoFull::MediaFailure("Không mở được MP3/AAC HTTPS; cần URL audio trực tiếp");
        }
      }
      if (media && played && Now() - last_pcm > 1000 &&
          !(app.GetMusic() && app.GetMusic()->IsPlaying()) &&
          !(app.GetRadio() && app.GetRadio()->IsPlaying())) {
        media = false;
        StopPlayers();
        app.GetAudioService().ClearMediaPcm();
        exclusive_media = false;
        Msg("Đã kết thúc phát PCM");
      }
      if(media&&(paused||speaking)&&!played)requested_at=Now();
      if (media && !paused && !speaking && requested_at &&
          Now() - requested_at > 20000 && !played) {
        TeoFull::MediaFailure("Không có PCM sau 20 giây; trở về hội thoại");
      }
    } catch (const std::exception &e) {
      TeoFull::MediaFailure(e.what());
    } catch (...) {
      TeoFull::MediaFailure("Lỗi tác vụ media");
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}
void LogRam() {
  const auto internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  const auto external = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
  const auto dma = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA;
  ESP_LOGI("TeoRAM", "internal total/free/min/largest=%u/%u/%u/%u PSRAM total/free=%u/%u DMA free/largest=%u/%u tasks=%u stack_min=%u AI=%d media=%d",
           unsigned(heap_caps_get_total_size(internal)), unsigned(heap_caps_get_free_size(internal)),
           unsigned(heap_caps_get_minimum_free_size(internal)), unsigned(heap_caps_get_largest_free_block(internal)),
           unsigned(heap_caps_get_total_size(external)), unsigned(heap_caps_get_free_size(external)),
           unsigned(heap_caps_get_free_size(dma)), unsigned(heap_caps_get_largest_free_block(dma)),
           unsigned(uxTaskGetNumberOfTasks()), unsigned(uxTaskGetStackHighWaterMark(nullptr)),
           int(Application::GetInstance().GetDeviceState()), int(TeoFull::MediaActive()));
}
void LogTasks() {
#if CONFIG_FREERTOS_USE_TRACE_FACILITY
  const auto capacity = uxTaskGetNumberOfTasks() + 4;
  if (capacity > 128) {
    ESP_LOGW("TeoRAM", "Too many tasks for bounded snapshot");
    return;
  }
  std::unique_ptr<TaskStatus_t, decltype(&heap_caps_free)> tasks(
      static_cast<TaskStatus_t*>(heap_caps_calloc(capacity, sizeof(TaskStatus_t),
                                                 MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)),
      heap_caps_free);
  if (!tasks) {
    ESP_LOGW("TeoRAM", "No PSRAM for task snapshot");
    return;
  }
  const auto count = uxTaskGetSystemState(tasks.get(), capacity, nullptr);
  for (UBaseType_t i = 0; i < count; ++i) {
    const auto& t = tasks.get()[i];
    ESP_LOGI("TeoRAM", "%s priority=%u state=%u stack_min=%u",
             t.pcTaskName, unsigned(t.uxCurrentPriority), unsigned(t.eCurrentState),
             unsigned(t.usStackHighWaterMark));
  }
#else
  ESP_LOGI("TeoRAM", "Tasks=%u console_stack_min=%u",
           unsigned(uxTaskGetNumberOfTasks()), unsigned(uxTaskGetStackHighWaterMark(nullptr)));
#endif
}
void Console(void *) {
  char line[512];
  int64_t high_test_until = 0;
  for (;;) {
    if (!fgets(line, sizeof(line), stdin)) {
      clearerr(stdin);
      vTaskDelay(pdMS_TO_TICKS(250));
      continue;
    }
    line[strcspn(line, "\r\n")] = 0;
    if (!strcmp(line, "TEO_MOTOR_HIGH_CONFIRM WHEELS_LIFTED")) {
      high_test_until = Now() + 10000;
      puts("Đã xác nhận một bài thử motor <=2 giây trong 10 giây.");
      continue;
    }
    if (!strcmp(line, "TEO_MEMORY")) {
      LogRam();
      LogTasks();
      const auto *app = esp_ota_get_running_partition();
      ESP_LOGI("TeoRAM", "PSRAM_min=%u slot=%s offset=0x%lx slot_capacity=%lu",
          unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM)), app ? app->label : "?",
          app ? (unsigned long)app->address : 0UL, app ? (unsigned long)app->size : 0UL);
      continue;
    }
    if (!strcmp(line, "TEO_NAV_START") || !strcmp(line, "TEO_SERVO_SCAN")) {
      puts(TeoMotor::StartNavigation(!strcmp(line, "TEO_SERVO_SCAN")) ? "Đã nhận" : "Từ chối do liên động");
      continue;
    }
    if (!strcmp(line, "TEO_NAV_STOP") || !strcmp(line, "TEO_SERVO_STOP")) {
      requested_sector = direct_angle = -1;
      TeoMotor::Stop();
      continue;
    }
    if (!strcmp(line, "TEO_NAV_STATUS") || !strcmp(line, "TEO_SCAN_STATUS") ||
        !strcmp(line, "TEO_SENSOR_STATUS")) {
      const auto v = TeoMotor::Snapshot();
      ESP_LOGI("TeoNav", "mode=%d PWM=%d,%d set=%d angle_cmd=%d cm=%d age_ms=%lld direction=%d reason=%s",
          int(v.mode), v.left, v.right, v.speed, angle.load(), distance.load(),
          static_cast<long long>(Now() - measured.load()), v.choice, v.reason);
      for (int k = 0; k < 9; ++k)
        if (v.sweep.samples[k].at)
          ESP_LOGI("TeoNav", "sector=%d cm=%d age_ms=%lld", k, v.sweep.samples[k].cm,
                   static_cast<long long>(Now() - v.sweep.samples[k].at));
      continue;
    }
    int deg, hi, low_us, high_us;
    char excess;
    if (!strcmp(line, "TEO_SERVO_CAL")) {
      std::lock_guard<std::mutex> lock(servo_lock);
      ESP_LOGI("TeoServo", "limits=%d/%d us=%d/%d", calibration.low, calibration.high,
               calibration.min_us, calibration.max_us);
      continue;
    }
    if (sscanf(line, "TEO_SERVO_CAL %d %d %d %d %c", &deg, &hi, &low_us, &high_us, &excess) == 4) {
      const teo::ServoConfig value{deg, hi, low_us, high_us};
      if (value.Valid() && TeoMotor::Idle() && !TeoFull::Interlock() && TeoMotor::BeginMaintenance(38)) {
        puts(SaveServo(value) ? "Đã lưu NVS" : "Lỗi ghi NVS");
        TeoMotor::EndMaintenance(38);
      } else puts("Hiệu chỉnh từ chối");
      continue;
    }
    if (sscanf(line, "TEO_SERVO_TEST %d %c", &deg, &excess) == 1) {
      if (TeoMotor::Idle() && !TeoFull::Interlock() && deg >= 10 && deg <= 170) direct_angle = deg;
      else puts("Servo: từ chối");
      continue;
    }
    if (!strcmp(line, "TEO_DISPLAY_STATUS")) {
      const auto value = TeoFace::DisplayValue();
      ESP_LOGI("TeoDisplay", "page=%u redraw_cycles_per_second=%u", value & 255, value >> 8);
      continue;
    }
    if (!strcmp(line, "TEO_DISPLAY_TEST")) { TeoFace::Select("system"); continue; }
    if (!strncmp(line, "TEO_DISPLAY_MODE ", 17)) {
      puts(TeoFace::Select(line + 17) ? "OK" : "Chế độ không hợp lệ");
      continue;
    }
    if (!strcmp(line, "TEO_RAM_STATUS") || !strcmp(line, "TEO_SYSTEM_STATUS")) {
      LogRam();
      if (!strcmp(line, "TEO_SYSTEM_STATUS"))
        ESP_LOGI("TeoSystem", "%s", TeoFull::Status().c_str());
      continue;
    }
    if (!strcmp(line, "HELP") || !strcmp(line, "TEO_HELP")) {
      puts("HELP | TEO_HELP | TEO_MOTOR_STATUS | TEO_MOTOR_STOP");
      puts("TEO_MOTOR_TEST L/R/B 1..40 [500/1000/5000/15000 [F/R [1..10000ms]]]");
      puts("TEO_SYSTEM_STATUS | TEO_RAM_STATUS | TEO_TASK_STATUS | TEO_AUDIO_STATUS | TEO_MEDIA_STATUS");
      puts("TEO_MIC_TEST | TEO_DAC_TEST 440/1000 | TEO_MEMORY | TEO_DISPLAY_STATUS | TEO_DISPLAY_TEST | TEO_DISPLAY_MODE name");
      puts("TEO_SERVO_TEST deg | TEO_SERVO_SCAN | TEO_SERVO_STOP | TEO_SERVO_CAL [min max min_us max_us]");
      puts("TEO_NAV_START | TEO_NAV_STOP | TEO_NAV_STATUS | TEO_SCAN_STATUS | TEO_SENSOR_STATUS");
      puts("TEO_MOTOR_HIGH_CONFIRM WHEELS_LIFTED");
      continue;
    }
    if (!strcmp(line, "TEO_TASK_STATUS")) { LogTasks(); continue; }
    if (!strcmp(line, "TEO_AUDIO_STATUS")) {
      ESP_LOGI("TeoAudio", "%s", TeoAudio::Status().c_str());
      continue;
    }
    if (!strcmp(line, "TEO_MEDIA_STATUS")) {
      ESP_LOGI("TeoFull", "%s", TeoFull::Status().c_str());
      continue;
    }
    if (!strcmp(line, "TEO_MOTOR_STATUS")) {
      ESP_LOGI("TeoMotor", "%s", TeoMotor::Status().c_str());
      continue;
    }
    if (!strcmp(line, "TEO_MIC_TEST")) {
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
    char side = 0, direction = 'F', extra = 0;
    int duty = 0, test_hz = 500, duration = 500;
    if (!strncmp(line, "TEO_MOTOR_TEST ", 15)) {
      const int fields = sscanf(line, "TEO_MOTOR_TEST %c %d %d %c %d %c",
                                &side, &duty, &test_hz, &direction, &duration, &extra);
      char tail = 0;
      const bool short_form = fields == 2 &&
          sscanf(line, "TEO_MOTOR_TEST %c %d %c", &side, &duty, &tail) == 2;
      char trailing = 0;
      const bool without_duration = fields == 4 &&
          sscanf(line, "TEO_MOTOR_TEST %c %d %d %c %c",
                 &side, &duty, &test_hz, &direction, &trailing) == 4;
      const bool high_confirmed = duty > 40 && high_test_until > Now();
      if (duty > 40) high_test_until = 0;
      if ((!short_form && fields != 3 && !without_duration && fields != 5) ||
          (side != 'L' && side != 'R' && side != 'B') ||
          (direction != 'F' && direction != 'R') ||
          !TeoMotor::StartSerialDiagnostic(side != 'R', side != 'L',
                                           direction == 'R', duty, test_hz, duration, high_confirmed))
        ESP_LOGW("TeoMotor", "Serial: TEO_MOTOR_TEST L/R/B 1..40 [500/1000/5000/15000 [F/R [1..10000ms]]]");
      continue;
    }
    if (!strcmp(line, "TEO_MOTOR_STOP")) {
      TeoMotor::Stop();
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
    memset(line,0,sizeof(line));
  }
}

void Hardware(void *) {
  teo_full::Button key;
  int64_t last_audio_tick = 0;
  bool raw_previous = false;
  int64_t trigger = 0;
  int sampling_sector = 4;
  int previous_cm = -1;
  for (;;) {
    auto now = Now();
    if (now - last_audio_tick >= 1000) {
      last_audio_tick = now;
      TeoAudio::Tick();
    }
    bool down = gpio_get_level(GPIO_NUM_38) == 0;
    button_down = down;
    if (down && !raw_previous) {
      TeoMotor::PhysicalStop();
      paused = true;
    }
    raw_previous = down;
    int event = key.Tick(down, now);
    if (event == 1) {
      halted = false;
      TeoMotor::ResetEmergency();
      paused = true;
      if (exclusive_media)
        TeoFull::Request("stop_listen");
      else
        Application::GetInstance().Schedule(
            []() { Application::GetInstance().StartListening(); });
    }
    if (event == 2) {
      TeoFace::Priority("Đã dừng motor, nhạc và hội thoại", 5000);
      halted = true;
      media = false;
      paused = true;
      TeoMotor::Stop();
      TeoFull::Request("stop");
      Application::GetInstance().Schedule(
          []() { Application::GetInstance().PauseForMaintenance(); });
    }
    const int sector = requested_sector.exchange(-1);
    const int direct = direct_angle.exchange(-1);
    if (!down && !halted && sector >= 0) {
      int degrees;
      { std::lock_guard<std::mutex> lock(servo_lock); degrees = calibration.Sector(sector); }
      if (!EnableSensor() || !Servo(degrees)) servo_fault = true;
      sampling_sector = sector;
      previous_cm = -1;
    } else if (!down && !halted && direct >= 0 && TeoMotor::Idle()) {
      Servo(direct);
      sampling_sector = -1;
      previous_cm = -1;
    }
    if (sensor) {
      auto width = pulse.exchange(0);
      if (width >= 116 && width <= 23200 && trigger > servo_at + 220 && now - trigger < 45) {
        const int cm = width / 58;
        const int filtered = previous_cm < 0 ? cm : std::min(previous_cm, cm);
        previous_cm = cm;
        distance = filtered;
        measured = trigger;
        if (sampling_sector >= 0)
          sampled = (static_cast<uint64_t>(trigger) << 16) |
                    (static_cast<uint64_t>(sampling_sector) << 9) | static_cast<unsigned>(filtered);
      }
      if (now - trigger >= 65) {
        if (now - measured > 260) { distance = -1; previous_cm = -1; }
        rise = 0;
        gpio_set_level(GPIO_NUM_39, 1);
        esp_rom_delay_us(10);
        gpio_set_level(GPIO_NUM_39, 0);
        trigger = now;
      }
    }
    // Conversation status is owned by Application. Do not overwrite the shared
    // TFT status bar.
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}
} // namespace
namespace TeoFull {
void Init() {
  static_assert(teo_full::PinUnique());
  gpio_config_t c = {};
  c.pin_bit_mask = 1ULL << 38;
  c.mode = GPIO_MODE_INPUT;
  c.pull_up_en = GPIO_PULLUP_ENABLE;
  gpio_config(&c);
  c = {};
  c.pin_bit_mask = 1ULL << 39;
  c.mode = GPIO_MODE_OUTPUT;
  gpio_config(&c);
  gpio_set_level(GPIO_NUM_39, 0);
  c = {};
  c.pin_bit_mask = 1ULL << 40;
  c.mode = GPIO_MODE_INPUT;
  c.intr_type = GPIO_INTR_ANYEDGE;
  c.pull_down_en = GPIO_PULLDOWN_ENABLE;
  gpio_config(&c);
  auto e = gpio_install_isr_service(0);
  echo_ready = (e == ESP_OK || e == ESP_ERR_INVALID_STATE) &&
               gpio_isr_handler_add(GPIO_NUM_40, Echo, nullptr) == ESP_OK;
  LoadServo();
  gpio_intr_disable(GPIO_NUM_40);
  ledc_timer_config_t t = {};
  t.speed_mode = LEDC_LOW_SPEED_MODE;
  t.timer_num = LEDC_TIMER_1;
  t.duty_resolution = LEDC_TIMER_14_BIT;
  t.freq_hz = 50;
  t.clk_cfg = LEDC_AUTO_CLK;
  ledc_channel_config_t ch = {};
  ch.gpio_num = 21;
  ch.speed_mode = LEDC_LOW_SPEED_MODE;
  ch.channel = LEDC_CHANNEL_4;
  ch.timer_sel = LEDC_TIMER_1;
  ch.duty = 0;
  servo_ready = ledc_timer_config(&t) == ESP_OK &&
                ledc_channel_config(&ch) ==
                    ESP_OK; // no pulse/movement until explicit command
  if (xTaskCreate(Hardware, "teo_button_range", 4096, nullptr, 5, nullptr) !=
      pdPASS)
    ESP_LOGE("TeoFull", "Button task unavailable");
  if (xTaskCreate(Console, "teo_serial", 4096, nullptr, 2, nullptr) != pdPASS)
    ESP_LOGE("TeoFull", "Serial diagnostics unavailable");
  if (xTaskCreate(Control, "teo_media_control", 8192, nullptr, 2, nullptr) !=
      pdPASS)
    ESP_LOGE("TeoFull", "Media task unavailable");
}
bool Halted() { return halted; }
bool MediaActive() { return media || exclusive_media; }
bool BlocksConversation() { return exclusive_media; }
// Idle alone can be observed before the application consumes the pause request.
bool PauseConversation() {
  enum class Pause { Queued, Running, Done, Cancelled };
  auto state = std::make_shared<std::atomic<Pause>>(Pause::Queued);
  auto &app = Application::GetInstance();
  app.Schedule([state]() {
    auto queued = Pause::Queued;
    if (!state->compare_exchange_strong(queued, Pause::Running))
      return;
    Application::GetInstance().PauseForMaintenance();
    state->store(Pause::Done);
  });
  for (int i = 0; i < 100 && state->load() != Pause::Done; ++i)
    vTaskDelay(pdMS_TO_TICKS(20));
  auto queued = Pause::Queued;
  state->compare_exchange_strong(queued, Pause::Cancelled);
  return state->load() == Pause::Done && app.GetDeviceState() == kDeviceStateIdle;
}

bool MediaReady() {
  return media && !paused && !speaking && !halted;
}
const char *Interlock() {
  if (button_down || gpio_get_level(GPIO_NUM_38) == 0) return "nut_vat_ly_dang_nhan";
  if (halted) return "dung_khan_cap_vat_ly";
  if (MediaActive()) return "dang_phat_nhac";
  return nullptr;
}
bool SensorFault() { return !servo_ready || !echo_ready || servo_fault; }
bool Point(int sector) {
  if (sector < 0 || sector > 8 || Interlock() || SensorFault()) return false;
  sampled = 0;
  requested_sector = sector;
  return true;
}
teo::EchoSample RangeAt(int sector) {
  const auto reading = sampled.load();
  if ((reading >> 9 & 15) != static_cast<unsigned>(sector)) return {};
  return {static_cast<int>(reading & 511), static_cast<int64_t>(reading >> 16)};
}
int ServoAngle() { return angle; }
MusicView MusicSnapshot() {
  std::lock_guard<std::mutex> lock(mu);
  MusicView view{{}, media.load(), paused.load(), played.load() > 0};
  size_t length = std::min(title.size(), sizeof(view.title)-1);
  while (length && (static_cast<unsigned char>(title[length]) & 0xc0) == 0x80)
    --length;
  memcpy(view.title, title.data(), length);
  return view;
}
const char *MotionBlock() {
  if (auto reason = Interlock()) return reason;
  if (!guard) return nullptr;
  const auto r = RangeAt(4);
  if (!r.Fresh(Now())) return "cam_bien_chua_san_sang";
  if (r.cm < teo::Clearance(40)) return "vat_can_phia_truoc";
  return nullptr;
}
bool MotionAllowed() { return MotionBlock() == nullptr; }
void StateChanged(int state) {
  TeoFace::State(state == kDeviceStateListening    ? TeoFace::Listening
                 : state == kDeviceStateSpeaking   ? TeoFace::Speaking
                 : state == kDeviceStateConnecting ? TeoFace::Thinking
                                                   : TeoFace::Idle);
  speaking = state == kDeviceStateSpeaking || state == kDeviceStateConnecting;
  if (state == kDeviceStateUpgrading) {
    paused = true;
    media = false;
    Request("stop");
  }
}
void PauseMedia(bool p) { paused = p; }
void MediaFailure(const char *reason) noexcept {
  TeoMotor::Stop();
  media = false;
  paused = true;
  try {
    Request("stop_error");
    Msg(reason);
    TeoFace::Priority(reason, 5000);
  } catch (...) {
    ESP_LOGE("TeoFull", "Media failed, no memory for UI");
  }
}
void DacWritten(size_t n) { dac += n; }
size_t DacCount() { return dac; }
void MediaWritten(size_t n) {
  if (n && media) {
    last_pcm = Now();
    if (!played.fetch_add(n))
      first_pcm = true;
  }
}
void Request(const std::string &a, const std::string &v) {
  if (a == "pause") {
    paused = true;
    return;
  }
  if (a == "resume") {
    paused = false;
    return;
  }
  if (a == "stop" || a == "stop_listen") {
    paused = true;
    media = false;
  }
  std::lock_guard<std::mutex> l(mu);
  action = a;
  value = v;
  message = "Đang xử lý, chưa xác nhận phát";
}
std::string Status() {
  std::lock_guard<std::mutex> l(mu);
  return (halted  ? "Dừng khẩn"
          : media ? (paused   ? "Tạm dừng "
                     : played ? "PCM đang phát "
                              : "Chờ PCM ") +
                        title
                  : "TÈO") +
         " | " +
         (sensor ? (distance < 0 ? std::string("HC mất tín hiệu")
                                 : std::to_string(distance.load()) + "cm")
                 : std::string("HC chưa bật")) +
         " | " + message;
}
void Observe(const std::string &text) {
  auto s = teo::Normalize(text);
  if (s == "dừng nhạc" || s == "tắt nhạc")
    Request("stop");
  else if (s == "tạm dừng nhạc")
    Request("pause");
  else if (s == "phát tiếp" || s == "tiếp tục nhạc")
    Request("resume");
  else if (s == "bài tiếp theo")
    Request("next");
  else if (TeoMotor::Idle() && !Interlock()) {
    if (s == "servo quay trái" || s == "nhìn sang trái" || s == "quay đầu trái") direct_angle = 170;
    else if (s == "servo quay phải" || s == "nhìn sang phải" || s == "quay đầu phải") direct_angle = 10;
    else if (s == "servo về giữa" || s == "nhìn thẳng") direct_angle = 90;
    else {
      int degrees;
      char extra;
      if (sscanf(s.c_str(), "servo quay %d độ %c", &degrees, &extra) == 1 &&
          s == "servo quay " + std::to_string(degrees) + " độ" &&
          degrees >= 10 && degrees <= 170)
        direct_angle = degrees;
    }
  }

}
std::string FindMusic(const std::string &q, const std::string &artist) {
  std::string terms = q + " " + artist;
  for (auto &c : terms)
    if (c == '\"' || c == '(' || c == ')' || c == ':')
      c = ' ';
  auto body = Json(
      "https://archive.org/advancedsearch.php?q=" +
      Encode("mediatype:audio AND licenseurl:*publicdomain* AND (" + terms +
             ")") +
      "&fl[]=identifier&fl[]=licenseurl&rows=1&page=" + std::to_string(page) +
      "&output=json");
  std::unique_ptr<cJSON, decltype(&cJSON_Delete)> j(cJSON_Parse(body.c_str()),
                                                    cJSON_Delete);
  auto response = j ? cJSON_GetObjectItem(j.get(), "response") : nullptr;
  auto row = cJSON_GetArrayItem(
      response ? cJSON_GetObjectItem(response, "docs") : nullptr, 0);
  auto id = Str(row, "identifier"), license = Str(row, "licenseurl");
  if (id.empty() || license.find("publicdomain") == std::string::npos)
    throw std::runtime_error("Không tìm thấy nguồn public-domain phù hợp");
  body = Json("https://archive.org/metadata/" + Encode(id) + "/metadata");
  j.reset(cJSON_Parse(body.c_str()));
  auto metadata = j ? cJSON_GetObjectItem(j.get(), "result") : nullptr;
  if (Str(metadata, "licenseurl").find("publicdomain") == std::string::npos)
    throw std::runtime_error("Metadata chưa xác nhận public-domain");
  {
    std::lock_guard<std::mutex> l(mu);
    title = Str(metadata, "title");
  }
  body = Json("https://archive.org/metadata/" + Encode(id) + "/files");
  j.reset(cJSON_Parse(body.c_str()));
  auto files = j ? cJSON_GetObjectItem(j.get(), "result") : nullptr;
  cJSON *f = nullptr;
  cJSON_ArrayForEach(f, files) {
    auto name = Str(f, "name");
    if (name.size() > 4 && name.substr(name.size() - 4) == ".mp3") {
      Msg("Nguồn " + id + "; " + license);
      return "https://archive.org/download/" + Encode(id) + "/" + Encode(name);
    }
  }
  throw std::runtime_error("Nguồn hợp pháp không có MP3 trực tiếp");
}
void RegisterTools() {
  auto &m = McpServer::GetInstance();
  m.AddTool("self.media.play_mp3",
            "Phát URL HTTPS MP3 trực tiếp bằng Helix. Không nhận trang "
            "HTML/Spotify/HLS. Trả trạng thái chờ; chỉ xác nhận đã xuất sau "
            "khi có PCM I2S, không khẳng định loa vật lý.",
            PropertyList({Property("url", kPropertyTypeString)}),
            [](const PropertyList &p) -> ReturnValue {
              Request("mp3_url", p["url"].value<std::string>());
              return Status();
            });
  m.AddTool("self.media.play_hls", "Phát URL HTTPS HLS AAC hợp lệ; trả trạng thái chờ PCM.",
            PropertyList({Property("url", kPropertyTypeString)}),
            [](const PropertyList &p) -> ReturnValue {
              const auto url = p["url"].value<std::string>();
              if (url.rfind("https://", 0) != 0 || url.find(".m3u8") == std::string::npos)
                return std::string("Cần URL HTTPS .m3u8 hợp lệ");
              Request("url", url);
              return Status();
            });
  m.AddTool("self.teo.status",
            "Đọc PCM thực, khoảng cách và lỗi; không xác nhận loa/bánh đã hoạt "
            "động vật lý.",
            PropertyList(),
            [](const PropertyList &) -> ReturnValue { return Status(); });
  m.AddTool("self.media.control",
            "pause/resume/stop/next; nút vật lý luôn dừng được offline. Chưa "
            "có wakeword Tèo ơi/AEC đã kiểm chứng.",
            PropertyList({Property("action", kPropertyTypeString)}),
            [](const PropertyList &p) -> ReturnValue {
              auto a = p["action"].value<std::string>();
              if (a != "pause" && a != "resume" && a != "stop" && a != "next")
                throw std::runtime_error("Lệnh không hợp lệ");
              Request(a);
              return Status();
            });
  m.AddTool("self.servo.move",
            "Quay SG90 GPIO21; cần nguồn5V riêng và GND chung, góc30–150. "
            "Không tự quay lúc boot.",
            PropertyList({Property("angle", kPropertyTypeInteger, 10, 170)}),
            [](const PropertyList &p) -> ReturnValue {
              if (!TeoMotor::Idle())
                throw std::runtime_error("Cần dừng motor");
              direct_angle = p["angle"].value<int>();
              return std::string("Đã xếp yêu cầu servo");
            });
  m.AddTool("self.sensor.enable",
            "Bật/tắt HC-SR04 TRIG39 ECHO40 qua chia áp. Bật thì dừng khi <25cm "
            "hoặc mất tín hiệu; không tự lái.",
            PropertyList({Property("enabled", kPropertyTypeBoolean)}),
            [](const PropertyList &p) -> ReturnValue {
              bool on = p["enabled"].value<bool>();
              TeoMotor::Stop();
              sensor = on;
              guard = on;
              distance = -1;
              measured = 0;
              pulse = 0;
              if (on) {
                if (!Point(4)) return std::string("Cảm biến chưa sẵn sàng");
              } else
                gpio_intr_disable(GPIO_NUM_40);
              return Status();
            });
  m.AddTool("self.display.teo",
      "Chọn auto, face, radar, motor, clock, music, system; hoặc blue, red, yellow, laugh, wink, happy, sad.",
      PropertyList({Property("action", kPropertyTypeString)}),
      [](const PropertyList &p) -> ReturnValue {
        const auto a = p["action"].value<std::string>();
        if (a == "sleep") { TeoMotor::Stop(); return std::string(TeoFace::Select("sleep") ? "Đã chọn" : "Lỗi"); }
        if (a == "wake") return std::string(TeoFace::Select("auto") ? "Đã chọn" : "Lỗi");
        if (TeoFace::Select(a.c_str()) || TeoFace::Style(a.c_str())) return std::string("Đã nhận yêu cầu");
        return std::string("Tùy chọn không hợp lệ");
      });
  m.AddTool("self.sensor.scan",
            "Quét30/90/150 khi đã dừng và cảm biến bật; không tự chạy bánh.",
            PropertyList(), [](const PropertyList &) -> ReturnValue {
              TeoMotor::StartNavigation(true);
              return Status();
            });
}
} // namespace TeoFull
