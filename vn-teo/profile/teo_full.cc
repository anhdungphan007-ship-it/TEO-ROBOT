#include "teo_full.h"
#include "application.h"
#include "audio_codec.h"
#include "board.h"
#include "display.h"
#include "features/music/music.h"
#include "mcp_server.h"
#include "teo_face.h"
#include "teo_full_policy.h"
#include "teo_motor.h"
#include "teo_motor_policy.h"
#include "teo_audio.h"
#include "teo_stream.h"
#include "teo_soundcloud_config.h"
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
#include <esp_flash.h>
#include <esp_image_format.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <nvs.h>
#include <memory>
#include <mutex>
#include <stdexcept>
namespace {
std::atomic<bool> reverse_scan{false};
std::atomic<bool> first_pcm{false}, exclusive_media{false};
std::atomic<bool> button_down{false}, halted{false}, paused{false},
    speaking{false}, media{false}, guard{false}, sensor{false}, scan{false};
std::atomic<int> distance{-1}, angle{90};
std::atomic<int64_t> measured{0}, requested_at{0}, servo_at{0}, last_pcm{0};
std::atomic<uint32_t> rise{0}, pulse{0};
std::atomic<size_t> dac{0}, played{0};
std::mutex mu;
std::string action, value, message = "Chưa phát", title, query;
bool soundcloud_source = false; // Owned by Control.
bool servo_ready = false;
std::mutex servo_mu;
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
bool Servo(int a) {
  std::lock_guard<std::mutex> lock(servo_mu);
  if (!servo_ready)
    return false;
  a = std::clamp(a, 30, 150);
  servo_at = Now(); // Invalidate the old front sample before changing PWM.
  if (ledc_set_duty_and_update(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_4,
                               teo_full::ServoDuty(a), 0) != ESP_OK) {
    distance = -1;
    return false;
  }
  angle = a;
  ESP_LOGI("TeoServo", "GPIO21 timer1 channel4 50Hz angle=%d duty=%d", a, teo_full::ServoDuty(a));
  return true;
}
void StopPlayers() {
  auto &app = Application::GetInstance();
  if (app.GetMusic())
    app.GetMusic()->StopStreaming();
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
std::string ResolveSoundCloud(const std::string &search, unsigned result) {
  const std::string endpoint = TEO_SOUNDCLOUD_RESOLVER;
  if (endpoint.empty())
    throw std::runtime_error("SoundCloud chưa cấu hình máy chủ OAuth");
  if (search.empty() || search.size() > 160 || result < 1 || result > 50)
    throw std::runtime_error("Từ khóa hoặc trang SoundCloud ngoài giới hạn");
  auto response = TeoStream::Text(endpoint + "?q=" + Encode(search) +
      "&index=" + std::to_string(result - 1), 8192);
  std::unique_ptr<cJSON, decltype(&cJSON_Delete)> json(cJSON_Parse(response.c_str()), cJSON_Delete);
  auto url = Str(json.get(), "stream_url");
  auto track = Str(json.get(), "title");
  if (Str(json.get(), "format") != "mp3" || url.rfind("https://", 0) != 0 || track.empty())
    throw std::runtime_error("SoundCloud chưa trả nguồn MP3 HTTPS phát được");
  std::lock_guard<std::mutex> lock(mu);
  title = track;
  return url;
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
      if (a == "music" || a == "soundcloud" || a == "next" || a == "url" ||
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
      } else if (a == "music" || a == "soundcloud" || a == "next") {
        StopPlayers();
        app.GetAudioService().ClearMediaPcm();
        if (a != "next") {
          soundcloud_source = a == "soundcloud";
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
        bool ok = app.GetMusic() &&
            (soundcloud_source
                 ? app.GetMusic()->StartStreaming(ResolveSoundCloud(query, page))
                 : app.GetMusic()->Download(query, ""));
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
        bool ok = app.GetMusic() && app.GetMusic()->StartStreaming(v);
        if (!ok) {
          TeoFull::MediaFailure("Không mở được MP3 HTTPS; cần URL audio trực tiếp");
        }
      } else if (a == "scan") {
        if (sensor && TeoMotor::Idle()) {
          scan = true;
          Servo(30);
        } else
          Msg("Cần bật cảm biến và dừng motor trước khi quét");
      }
      if (media && !played && requested_at && Now() - requested_at > 2000 &&
          !(app.GetMusic() && app.GetMusic()->IsPlaying())) {
        TeoFull::MediaFailure("Nguồn đã đóng trước khung PCM đầu tiên");
      }
      if (media && played && Now() - last_pcm > 1000 &&
          !(app.GetMusic() && app.GetMusic()->IsPlaying())) {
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
void Usage(const char *label, size_t total, size_t used, const char *unit) {
  used = std::min(used, total);
  const auto percent = total ? unsigned(1000ULL * used / total) : 0U;
  ESP_LOGI("TeoMemory", "%s total=%u used=%u free=%u %s used=%u.%u%%",
           label, unsigned(total), unsigned(used), unsigned(total - used), unit,
           percent / 10U, percent % 10U);
}
void LogMemory() {
  for (auto caps : {MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT,
                    MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT}) {
    multi_heap_info_t info = {};
    heap_caps_get_info(&info, caps);
    Usage(caps & MALLOC_CAP_SPIRAM ? "PSRAM heap" : "SRAM internal heap",
          info.total_allocated_bytes + info.total_free_bytes, info.total_allocated_bytes, "bytes");
    ESP_LOGI("TeoMemory", "largest=%u low_water=%u free_blocks=%u allocated_blocks=%u",
             unsigned(info.largest_free_block), unsigned(info.minimum_free_bytes),
             unsigned(info.free_blocks), unsigned(info.allocated_blocks));
  }
  LogRam();
  const auto running = esp_ota_get_running_partition();
  uint32_t flash = 0;
  uint32_t table_end = 0;
  auto it = esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, nullptr);
  while (it) {
    auto part = esp_partition_get(it);
    table_end = std::max(table_end, part->address + part->size);
    ESP_LOGI("TeoMemory", "%s offset=0x%lx size=%lu%s", part->label,
             static_cast<unsigned long>(part->address), static_cast<unsigned long>(part->size),
             running && running->address == part->address ? " active" : "");
    if (part->type == ESP_PARTITION_TYPE_APP && TeoMotor::Idle() && !TeoFull::MediaActive()) {
      esp_partition_pos_t pos = {};
      pos.offset = part->address;
      pos.size = part->size;
      esp_image_metadata_t image = {};
      if (esp_image_get_metadata(&pos, &image) == ESP_OK && image.image_len <= part->size)
        Usage(part->label, part->size, image.image_len, "image bytes");
      else
        ESP_LOGI("TeoMemory", "%s không đọc được metadata ảnh; occupancy=unknown", part->label);
    }
    it = esp_partition_next(it);
  }
  esp_partition_iterator_release(it);
  if (esp_flash_get_size(nullptr, &flash) == ESP_OK)
    Usage("Flash footprint reserved through partition end", flash, table_end, "bytes");
  for (const char *label : {"nvs", "robot_data"}) {
    nvs_stats_t stats = {};
    if (nvs_get_stats(label, &stats) == ESP_OK)
      Usage(label, stats.total_entries, stats.used_entries, "NVS entries");
    else
      ESP_LOGI("TeoMemory", "%s chưa có thống kê NVS khả dụng", label);
  }
  LogTasks();
}
void Console(void *) {
  char line[512];
  for (;;) {
    if (!fgets(line, sizeof(line), stdin)) {
      clearerr(stdin);
      vTaskDelay(pdMS_TO_TICKS(250));
      continue;
    }
    line[strcspn(line, "\r\n")] = 0;
    if (!strcmp(line, "TEO_MEMORY")) { LogMemory(); continue; }
    if (!strcmp(line, "TEO_RAM_STATUS") || !strcmp(line, "TEO_SYSTEM_STATUS")) {
      LogRam();
      if (!strcmp(line, "TEO_SYSTEM_STATUS"))
        ESP_LOGI("TeoSystem", "%s", TeoFull::Status().c_str());
      continue;
    }
    if (!strcmp(line, "HELP") || !strcmp(line, "TEO_HELP")) {
      puts("HELP | TEO_HELP | TEO_MEMORY | TEO_SYSTEM_STATUS | TEO_RAM_STATUS | TEO_TASK_STATUS");
      puts("TEO_AUDIO_STATUS | TEO_MIC_TEST | TEO_DAC_TEST 440/1000 | TEO_MEDIA_STATUS");
      puts("TEO_MOTOR_STATUS | TEO_MOTOR_STOP | TEO_MOTOR_TEST L/R/B duty [Hz [F/R [ms]]]");
      puts("TEO_SERVO_TEST 30..150 | TEO_SERVO_REVERSE 0/1 | TEO_RANGE_TEST | TEO_TFT_TEST | TEO_BUTTON_STATUS");
      continue;
    }
    if (!strcmp(line, "TEO_RANGE_TEST")) {
      ESP_LOGI("TeoRange", "TRIG39 ECHO40 enabled=%d angle=%d cm=%d age_ms=%lld",
               int(sensor.load()), angle.load(), distance.load(),
               static_cast<long long>(Now() - measured.load()));
      continue;
    }
    if (!strcmp(line, "TEO_BUTTON_STATUS")) {
      ESP_LOGI("TeoButton", "GPIO38 raw=%d pressed=%d emergency=%d",
               gpio_get_level(GPIO_NUM_38), int(button_down.load()), int(halted.load()));
      continue;
    }
    if (!strcmp(line, "TEO_TFT_TEST")) {
      TeoFace::Priority("TFT GPIO12/11/10/9/14", 3500);
      continue;
    }
    int servo_test = 0;
    char servo_extra = 0;
    if (!strncmp(line, "TEO_SERVO_TEST ", 15)) {
      if (sscanf(line + 15, "%d %c", &servo_test, &servo_extra) != 1 ||
          servo_test < 30 || servo_test > 150 || !TeoMotor::Idle() ||
          button_down || halted || !Servo(servo_test))
        ESP_LOGW("TeoServo", "Servo test từ chối");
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
      if ((!short_form && fields != 3 && !without_duration && fields != 5) ||
          (side != 'L' && side != 'R' && side != 'B') ||
          (direction != 'F' && direction != 'R') ||
          !TeoMotor::StartSerialDiagnostic(side != 'R', side != 'L',
                                           direction == 'R', duty, test_hz, duration))
        ESP_LOGW("TeoMotor", "Serial: TEO_MOTOR_TEST L/R/B 1..100 [500/1000/5000/15000 [F/R [1..10000ms]]]");
      continue;
    }
    if (!strcmp(line, "TEO_SERVO_REVERSE 0") || !strcmp(line, "TEO_SERVO_REVERSE 1")) {
      if (TeoMotor::Idle()) {
        reverse_scan = line[strlen(line) - 1] == '1';
        ESP_LOGI("TeoAvoid", "servo scan reverse=%d", int(reverse_scan.load()));
      }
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
    if (line[0]) ESP_LOGW("TeoSerial", "Lệnh không hỗ trợ. Gõ HELP.");
  }
}

void Hardware(void *) {
  teo_full::Button key;
  int64_t last_audio_tick = 0;
  bool raw_previous = false;
  int64_t trigger = 0, turn = 0;
  int scan_step = 0;
  for (;;) {
    auto now = Now();
    if (now - last_audio_tick >= 1000) {
      last_audio_tick = now;
      TeoAudio::Tick();
    }
    bool down = gpio_get_level(GPIO_NUM_38) == 0;
    button_down = down;
    if (down && !raw_previous) {
      TeoMotor::Stop();
      paused = true;
    }
    raw_previous = down;
    int event = key.Tick(down, now);
    if (event == 1) {
      halted = false;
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
    if (sensor) {
      auto width = pulse.exchange(0);
      if (width >= 116 && width <= 23200 && trigger > servo_at + 200) {
        distance = width / 58;
        measured = trigger;
      }
      if (now - trigger >= 60) {
        if (now - measured > 350)
          distance = -1;
        gpio_set_level(GPIO_NUM_39, 1);
        esp_rom_delay_us(10);
        gpio_set_level(GPIO_NUM_39, 0);
        trigger = now;
      }

      if (!scan) {
        scan_step = 0;
        turn = 0;
      }
      if (scan && turn == 0)
        turn = now;
      if (scan && now - turn >= 500) {
        if (!TeoMotor::Idle()) {
          scan = false;
        } else {
          scan_step++;
          Servo(scan_step == 1 ? 90 : scan_step == 2 ? 150 : 90);
          if (scan_step >= 3)
            scan = false;
          turn = now;
        }
      }
    }
    const auto next_angle = TeoMotor::RangeTick(distance, angle, measured, servo_at, guard,
                                                  !button_down && !halted && !TeoFull::MediaActive(),
                                                  reverse_scan ? 30 : 150,
                                                  reverse_scan ? 150 : 30);
    if (next_angle >= 0 && next_angle != angle && !Servo(next_angle))
      TeoMotor::Stop();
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
  const bool echo_ready = (e == ESP_OK || e == ESP_ERR_INVALID_STATE) &&
      gpio_isr_handler_add(GPIO_NUM_40, Echo, nullptr) == ESP_OK;
  if (!echo_ready)
    ESP_LOGE("TeoRange", "Không đăng ký được ISR GPIO40");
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
  // Manual starts with front ranging armed. Motor remains idle at boot.
  guard = true;
  if (echo_ready && servo_ready && Servo(90) && gpio_intr_enable(GPIO_NUM_40) == ESP_OK)
    sensor = true;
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
bool ArmVoiceMotor() {
  if (button_down || halted || MediaActive() || !sensor || scan)
    return false;
  if (angle != 90 && !Servo(90))
    return false;
  return true; // A later movement still requires fresh, clear front range.
}
bool MotionAllowed() {
  return !button_down && !halted && !MediaActive() &&
         (!guard || (!scan && angle == 90 && measured > servo_at + 200)) &&
         teo_full::SafeRange(distance, Now() - measured, guard);
}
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
  if ((s == "bật chế độ tự động né vật cản" || s == "bat che do tu dong ne vat can") &&
      TeoMotor::AutoEnabled()) {
    gpio_intr_enable(GPIO_NUM_40);
    sensor = true;
    guard = true;
    scan = false;
    Servo(90);
    Msg("AUTO_AVOID đã bật. Nói tự động di chuyển để bắt đầu");
    return;
  }
  if (s == "quét bên trái" || s == "quet ben trai") {
    if (TeoMotor::Idle()) Servo(reverse_scan ? 30 : 150);
    return;
  }
  if (s == "quét bên phải" || s == "quet ben phai") {
    if (TeoMotor::Idle()) Servo(reverse_scan ? 150 : 30);
    return;
  }
  if (s == "kiểm tra vật cản" || s == "khoảng cách phía trước bao nhiêu?") {
    TeoFace::Priority(Status().c_str(), 5000);
    return;
  }
  for (const std::string prefix : {"mở nhạc soundcloud", "phát nhạc soundcloud",
                                   "mở nhạc trên soundcloud", "mo nhac soundcloud"}) {
    if (s == prefix) {
      TeoFace::Priority("Nói mở nhạc SoundCloud + tên bài", 5000);
      return;
    }
    if (s.rfind(prefix + " ", 0) == 0) {
      Request("soundcloud", s.substr(prefix.size() + 1));
      return;
    }
  }
  if (s == "dừng nhạc" || s == "tắt nhạc")
    Request("stop");
  else if (s == "tạm dừng nhạc")
    Request("pause");
  else if (s == "phát tiếp" || s == "tiếp tục nhạc")
    Request("resume");
  else if (s == "bài tiếp theo")
    Request("next");
  else if (s == "servo quay trái") {
    if (TeoMotor::Idle())
      Servo(30);
  } else if (s == "servo quay phải") {
    if (TeoMotor::Idle())
      Servo(150);
  } else if (s == "servo về giữa") {
    if (TeoMotor::Idle())
      Servo(90);
  }
}
std::string FindMusic(const std::string &q, const std::string &artist) {
  std::string terms = q + " " + artist;
  for (auto &c : terms)
    if (c == '\"' || c == '(' || c == ')' || c == ':')
      c = ' ';
  auto body = Json(
      "https://archive.org/advancedsearch.php?q=" +
      Encode("mediatype:audio AND collection:audio_music AND licenseurl:*publicdomain* AND title:\"" + terms + "\"") +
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
  m.AddTool("self.music.soundcloud",
            "Tìm và yêu cầu phát SoundCloud theo tên bài hoặc nghệ sĩ. Chỉ xác nhận khi có PCM.",
            PropertyList({Property("query", kPropertyTypeString)}),
            [](const PropertyList &p) -> ReturnValue {
              if (!TEO_SOUNDCLOUD_RESOLVER[0])
                return std::string("SoundCloud chưa cấu hình máy chủ OAuth");
              auto search = p["query"].value<std::string>();
              if (search.empty() || search.size() > 160)
                return std::string("Từ khóa SoundCloud ngoài giới hạn");
              Request("soundcloud", search);
              return std::string("Đang chờ máy chủ tìm nguồn, chưa phát PCM");
            });
  m.AddTool("self.media.play_mp3",
            "Phát URL HTTPS MP3 trực tiếp bằng Helix. Không nhận trang "
            "HTML/Spotify/HLS. Trả trạng thái chờ; chỉ xác nhận đã xuất sau "
            "khi có PCM I2S, không khẳng định loa vật lý.",
            PropertyList({Property("url", kPropertyTypeString)}),
            [](const PropertyList &p) -> ReturnValue {
              Request("mp3_url", p["url"].value<std::string>());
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
            "Servo về giữa khi arm cảm biến.",
            PropertyList({Property("angle", kPropertyTypeInteger, 30, 150)}),
            [](const PropertyList &p) -> ReturnValue {
              if (!TeoMotor::Idle())
                throw std::runtime_error("Cần dừng motor");
              scan = false;
              if (!Servo(p["angle"].value<int>()))
                throw std::runtime_error("LEDC servo lỗi");
              return std::string("Đã xuất PWM servo, chưa có phản hồi vị trí");
            });
  m.AddTool("self.sensor.enable",
            "Bật/tắt HC-SR04 TRIG39 ECHO40 qua chia áp. Ngưỡng tiến thử nghiệm 25/40/60cm "
            "và dừng khi mất tín hiệu.",
            PropertyList({Property("enabled", kPropertyTypeBoolean)}),
            [](const PropertyList &p) -> ReturnValue {
              bool on = p["enabled"].value<bool>();
              TeoMotor::Stop();
              sensor = on;
              guard = true;
              distance = -1;
              measured = 0;
              pulse = 0;
              if (on) {
                gpio_intr_enable(GPIO_NUM_40);
                Servo(90);
              } else
                gpio_intr_disable(GPIO_NUM_40);
              return Status();
            });
  m.AddTool("self.sensor.scan",
            "Quét30/90/150 khi đã dừng và cảm biến bật; không tự chạy bánh.",
            PropertyList(), [](const PropertyList &) -> ReturnValue {
              Request("scan");
              return Status();
            });
}
} // namespace TeoFull
