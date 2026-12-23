#include "teo_full.h"
#include "application.h"
#include "mcp_server.h"
#include "teo_audio.h"
#include "teo_face.h"
#include "teo_full_policy.h"
#include "teo_motor.h"
#include "teo_web.h"
#include "teo_motor_policy.h"
#include "teo_sensor_policy.h"
#include "teo_auto_policy.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <driver/gpio.h>
#include <driver/ledc.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_rom_sys.h>
#include <esp_timer.h>
#include <memory>
#include <mutex>
#include <stdexcept>
namespace {
std::atomic<bool> button_down{false}, halted{false}, sensor{true}, scan{false},
    online{false}, hardware_ok{false};
std::atomic<int> distance{-1}, raw_distance{-1}, angle{90},
    range_block{int(teo_sensor::Block::Unknown)};
std::atomic<int64_t> measured{0}, servo_at{0};
std::atomic<size_t> dac{0};
std::atomic<unsigned> echo_timeouts{0}, echo_invalid{0}, echo_valid{0};
std::atomic<int> auto_state{int(teo_auto::State::Off)}, left_cm{-1}, center_cm{-1}, right_cm{-1};
std::atomic<bool> auto_scan{false};
bool servo_ready = false;
std::atomic<int> scan_request{0};
portMUX_TYPE echo_mux = portMUX_INITIALIZER_UNLOCKED;
volatile bool echo_armed = false, echo_risen = false, echo_done = false;
volatile uint32_t echo_trigger_us = 0, echo_rise_us = 0, echo_width_us = 0,
                  echo_done_us = 0;
int64_t Now() { return esp_timer_get_time() / 1000; }
void IRAM_ATTR Echo(void *) {
  const uint32_t now = uint32_t(esp_timer_get_time());
  const bool high = gpio_get_level(GPIO_NUM_40);
  portENTER_CRITICAL_ISR(&echo_mux);
  if (echo_armed &&
      uint32_t(now - echo_trigger_us) <= teo_sensor::EchoTimeoutUs) {
    if (high && !echo_risen) {
      echo_risen = true;
      echo_rise_us = now;
    } else if (!high && echo_risen) {
      echo_width_us = now - echo_rise_us;
      echo_done_us = now;
      echo_done = true;
      echo_armed = false;
    }
  }
  portEXIT_CRITICAL_ISR(&echo_mux);
}
bool Servo(int a) {
  if (!servo_ready)
    return false;
  a = std::clamp(a, 30, 150);
  portENTER_CRITICAL(&echo_mux);
  echo_armed=false; echo_done=false; echo_risen=false;
  portEXIT_CRITICAL(&echo_mux);
  range_block = int(teo_sensor::Block::Unknown);
  measured = 0;
  distance = -1;
  raw_distance = -1;
  TeoFace::ServoMotion();
  if (ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_4,
                    teo_full::ServoDuty(a)) != ESP_OK ||
      ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_4) != ESP_OK) {
    hardware_ok = false;
    return false;
  }
  angle = a;
  servo_at = Now();
  range_block = int(teo_sensor::Block::Unknown);
  measured = 0;
  distance = -1;
  raw_distance = -1;
  return true;
}
bool StartPing() {
  if(gpio_get_level(GPIO_NUM_40)!=0)return false;
  const uint32_t now = uint32_t(esp_timer_get_time());
  portENTER_CRITICAL(&echo_mux);
  if(echo_armed){portEXIT_CRITICAL(&echo_mux);return false;}
  echo_armed = true;
  echo_risen = false;
  echo_done = false;
  echo_trigger_us = now;
  portEXIT_CRITICAL(&echo_mux);
  gpio_set_level(GPIO_NUM_39, 1);
  esp_rom_delay_us(10);
  gpio_set_level(GPIO_NUM_39, 0);
  return true;
}
void LogRam() {
  const auto internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  const auto external = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
  const auto dma = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA;
  ESP_LOGI(
      "TeoRAM",
      "internal total/free/min/largest=%u/%u/%u/%u PSRAM total/free=%u/%u DMA "
      "free/largest=%u/%u tasks=%u stack_min=%u AI=%d media_removed=%d",
      unsigned(heap_caps_get_total_size(internal)),
      unsigned(heap_caps_get_free_size(internal)),
      unsigned(heap_caps_get_minimum_free_size(internal)),
      unsigned(heap_caps_get_largest_free_block(internal)),
      unsigned(heap_caps_get_total_size(external)),
      unsigned(heap_caps_get_free_size(external)),
      unsigned(heap_caps_get_free_size(dma)),
      unsigned(heap_caps_get_largest_free_block(dma)),
      unsigned(uxTaskGetNumberOfTasks()),
      unsigned(uxTaskGetStackHighWaterMark(nullptr)),
      int(Application::GetInstance().GetDeviceState()), 1);
}
void LogTasks() {
#if CONFIG_FREERTOS_USE_TRACE_FACILITY
  const auto capacity = uxTaskGetNumberOfTasks() + 4;
  if (capacity > 128) {
    ESP_LOGW("TeoRAM", "Too many tasks for bounded snapshot");
    return;
  }
  std::unique_ptr<TaskStatus_t, decltype(&heap_caps_free)> tasks(
      static_cast<TaskStatus_t *>(heap_caps_calloc(
          capacity, sizeof(TaskStatus_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)),
      heap_caps_free);
  if (!tasks) {
    ESP_LOGW("TeoRAM", "No PSRAM for task snapshot");
    return;
  }
  const auto count = uxTaskGetSystemState(tasks.get(), capacity, nullptr);
  for (UBaseType_t i = 0; i < count; ++i) {
    const auto &t = tasks.get()[i];
    ESP_LOGI("TeoRAM", "%s priority=%u state=%u stack_min=%u", t.pcTaskName,
             unsigned(t.uxCurrentPriority), unsigned(t.eCurrentState),
             unsigned(t.usStackHighWaterMark));
  }
#else
  ESP_LOGI("TeoRAM", "Tasks=%u console_stack_min=%u",
           unsigned(uxTaskGetNumberOfTasks()),
           unsigned(uxTaskGetStackHighWaterMark(nullptr)));
#endif
}
bool StartAuto() {
  if(!hardware_ok || !sensor || halted || button_down) return false;
  return TeoMotor::AutoEnable();
}
std::string AutoStatus() {
  char b[160];
  snprintf(b,sizeof(b),"AUTO %s %s PWM=%d%% scan L=%d C=%d R=%d cm",
    TeoMotor::AutoEnabled()?"ON":"OFF",
    teo_auto::Name(static_cast<teo_auto::State>(auto_state.load())),
    TeoMotor::AutoSpeed(),left_cm.load(),center_cm.load(),right_cm.load());
  return b;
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
    if (!strcmp(line, "TEO_RAM_STATUS") || !strcmp(line, "TEO_SYSTEM_STATUS")) {
      LogRam();
      if (!strcmp(line, "TEO_SYSTEM_STATUS"))
        ESP_LOGI("TeoSystem", "%s", TeoFull::Status().c_str());
      continue;
    }
    if (!strcmp(line,"TEO_WEB_ON")||!strcmp(line,"TEO_WEB_OFF")) {
      const bool on=!strcmp(line,"TEO_WEB_ON");Application::GetInstance().Schedule([on](){if(on)TeoWeb::Enable();else TeoWeb::Disable();});continue;
    }
    if (!strncmp(line,"TEO_SPEED ",10)) {
      int duty=0;char extra=0;
      if(sscanf(line+10,"%d %c",&duty,&extra)==1 && TeoMotor::SetSpeed(duty)) ESP_LOGI("TeoMotor","PWM selected=%d auto=%d",TeoMotor::SelectedSpeed(),TeoMotor::AutoSpeed());
      else puts("TEO_SPEED 40..100 step 5; rejected");
      continue;
    }
    if (!strcmp(line,"TEO_AUTO_START")) {
      ESP_LOGI("TeoAuto","%s",StartAuto()?"AUTO START":"AUTO rejected: motor/sensor unavailable");
      continue;
    }
    if (!strcmp(line,"TEO_AUTO_STOP")) { TeoMotor::Stop(); continue; }
    if (!strcmp(line,"TEO_AUTO_STATUS") || !strcmp(line,"TEO_SCAN_STATUS")) {
      ESP_LOGI("TeoAuto","%s",AutoStatus().c_str()); continue;
    }
    if (!strcmp(line,"TEO_SENSOR_STATUS")) {
      ESP_LOGI("TeoSensor","%s raw=%d",TeoFull::Status().c_str(),raw_distance.load()); continue;
    }
    if (!strcmp(line, "HELP") || !strcmp(line, "TEO_HELP")) {
      puts("HELP | TEO_HELP | TEO_MOTOR_STATUS | TEO_MOTOR_STOP");
      puts("TEO_MOTOR_FORWARD | TEO_MOTOR_BACKWARD | TEO_MOTOR_LEFT | "
           "TEO_MOTOR_RIGHT [40/75/100 ms]");
      puts("TEO_MOTOR_TEST L/R/B 1..40 [500/1000/5000/15000 [F/R "
           "[1..10000ms]]]");
      puts("TEO_SYSTEM_STATUS | TEO_RAM_STATUS | TEO_TASK_STATUS | "
           "TEO_AUDIO_STATUS");
      puts("TEO_WEB_ON | TEO_WEB_OFF | TEO_SPEED 40..100 step 5");
      puts("TEO_AUTO_START | TEO_AUTO_STOP | TEO_AUTO_STATUS | TEO_SENSOR_STATUS | TEO_SCAN_STATUS");
      puts("TEO_MIC_TEST | TEO_DAC_TEST 440/1000");
      continue;
    }
    if (!strcmp(line, "TEO_TASK_STATUS")) {
      LogTasks();
      continue;
    }
    if (!strcmp(line, "TEO_AUDIO_STATUS")) {
      ESP_LOGI("TeoAudio", "%s", TeoAudio::Status().c_str());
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
    if (TeoMotor::HandleSerial(line))
      continue;
    char side = 0, direction = 'F', extra = 0;
    int duty = 0, test_hz = 500, duration = 500;
    if (!strncmp(line, "TEO_MOTOR_TEST ", 15)) {
      const int fields = sscanf(line, "TEO_MOTOR_TEST %c %d %d %c %d %c", &side,
                                &duty, &test_hz, &direction, &duration, &extra);
      char tail = 0;
      const bool short_form =
          fields == 2 &&
          sscanf(line, "TEO_MOTOR_TEST %c %d %c", &side, &duty, &tail) == 2;
      char trailing = 0;
      const bool without_duration =
          fields == 4 && sscanf(line, "TEO_MOTOR_TEST %c %d %d %c %c", &side,
                                &duty, &test_hz, &direction, &trailing) == 4;
      if ((!short_form && fields != 3 && !without_duration && fields != 5) ||
          (side != 'L' && side != 'R' && side != 'B') ||
          (direction != 'F' && direction != 'R') ||
          !TeoMotor::StartSerialDiagnostic(side != 'R', side != 'L',
                                           direction == 'R', duty, test_hz,
                                           duration))
        ESP_LOGW("TeoMotor", "Serial: TEO_MOTOR_TEST L/R/B 1..40 "
                             "[500/1000/5000/15000 [F/R [1..10000ms]]]");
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
    memset(line, 0, sizeof(line));
  }
}

void Hardware(void *) {
  teo_full::Button key;
  teo_sensor::Guard range;
  teo_auto::Navigator nav;
  uint64_t nav_epoch=0;
  int side_sample=-1, side_count=0;
  int64_t side_stamp=-1, last_servo=-1;
  int64_t last_audio = 0, last_ping = -1000, last_view = 0, last_ram = 0,
          turn = 0, last_range_log = -1000;
  int step = 0;
  bool previous_down = false;
  for (;;) {
    const auto now = Now();
    if (now - last_audio >= 1000) {
      last_audio = now;
      TeoAudio::Tick();
      if(TeoWeb::LowMemory())Application::GetInstance().Schedule([](){if(TeoWeb::LowMemory())TeoWeb::Disable();});
    }
    const bool down = gpio_get_level(GPIO_NUM_38) == 0;
    button_down = down;
    if (down && !previous_down)
      TeoMotor::Stop();
    previous_down = down;
    const int event = key.Tick(down, now);
    if (event == 1) {
      halted = false;
      TeoMotor::ResetEmergency();
      Application::GetInstance().Schedule(
          []() { Application::GetInstance().StartListening(); });
    }
    if (event == 2) {
      halted = true;
      TeoMotor::Stop();
      TeoFace::Priority("Đã dừng motor và hội thoại", 5000);
      Application::GetInstance().Schedule(
          []() { Application::GetInstance().PauseForMaintenance(); });
    }
    const bool moving = TeoMotor::Moving();
    const auto epoch=TeoMotor::AutoEpoch();
    const bool autonomous=TeoMotor::AutoEnabled();
    if(epoch!=nav_epoch){nav={};nav_epoch=epoch;}
    if(!autonomous && auto_scan.exchange(false)) {
      scan=false; Servo(90); range.Invalid(); side_sample=-1; side_count=0; side_stamp=-1;
    }
    if(last_servo!=servo_at.load()){
      last_servo=servo_at.load();range.Invalid();side_sample=-1;side_count=0;side_stamp=-1;
    }
    bool done = false, timeout = false;
    uint32_t width = 0, stamp = 0;
    portENTER_CRITICAL(&echo_mux);
    if (echo_done) {
      done = true;
      width = echo_width_us;
      stamp = echo_done_us;
      echo_done = false;
    }
    if (echo_armed && uint32_t(uint32_t(esp_timer_get_time()) -
                               echo_trigger_us) > teo_sensor::EchoTimeoutUs) {
      echo_armed = false;
      timeout = true;
    }
    portEXIT_CRITICAL(&echo_mux);
    if (done) {
      const auto age_us = uint32_t(uint32_t(esp_timer_get_time()) - stamp);
      if (age_us <= teo_sensor::EchoTimeoutUs && width >= 116 && width <= 23200 &&
          now-int64_t(age_us/1000)-servo_at.load()>=teo_auto::SettleMs) {
        const int cm=int(width/58);
        if(angle==90){range.Sample(cm,now-int64_t(age_us/1000));++echo_valid;}
        else {++echo_valid;side_sample=side_count?std::min(side_sample,cm):cm; if(++side_count>=2)side_stamp=now-int64_t(age_us/1000);}
      } else {
        range.Invalid();side_sample=-1;side_count=0;side_stamp=-1;
        ++echo_invalid;
      }
    }
    if (timeout) {
      range.Invalid();side_sample=-1;side_count=0;side_stamp=-1;
      ++echo_timeouts;
    }
    const bool centered = sensor && hardware_ok && !scan && angle == 90 &&
                          now - servo_at.load() >= teo_sensor::SettleMs;
    range.Tick(now, centered);
    distance = range.cm;
    raw_distance = range.raw_cm;
    measured = range.measured < 0 ? 0 : range.measured;
    const int previous = range_block.exchange(int(range.block));
    if (previous != int(range.block) && now-last_range_log>=500) {
      last_range_log=now;
      ESP_LOGI("TeoSensor",
               "Range state=%d cm=%d raw=%d age=%lldms; threshold<=10, "
               "clear1s; never replay motor",
               int(range.block), range.cm, range.raw_cm,
               static_cast<long long>(
                   range.measured < 0 ? -1 : now - range.measured));
    }
    if (!range.Allowed(now, centered) && moving) {
      if(autonomous && !TeoFull::HardMotionBlock()) TeoMotor::AutoBrake();
      else TeoMotor::Stop();
    }
    if (sensor && hardware_ok && now-servo_at.load()>=teo_auto::SettleMs &&
        now - last_ping >=
            (moving ? teo_sensor::MovingPingMs : teo_sensor::IdlePingMs)) {
      last_ping = now;
      if(!StartPing()){
        ++echo_invalid;range.Invalid();side_count=0;side_sample=-1;side_stamp=-1;
        range_block=int(teo_sensor::Block::Unknown);measured=0;distance=-1;raw_distance=-1;
        if(moving){if(autonomous)TeoMotor::AutoBrake();else TeoMotor::Stop();}
      }
    }
    const bool side=angle!=90;
    const int64_t stamp2=side?side_stamp:range.measured;
    const bool fresh=stamp2>=0 && stamp2<=now && now-stamp2<=teo_sensor::StaleMs &&
       (side || nav.state!=teo_auto::State::CenterScan || range.count>=2);
    const auto output=nav.Tick(now,{TeoMotor::AutoEnabled(),range.Allowed(now,centered),
      fresh,TeoMotor::Moving(),side?side_sample:range.cm,side?side_sample:range.raw_cm,stamp2,teo_auto::AvoidForDuty(TeoMotor::AutoSpeed())});
    const int prev_auto=auto_state.exchange(int(nav.state));
    left_cm=nav.left;center_cm=nav.center;right_cm=nav.right;
    if(prev_auto!=int(nav.state) && nav.state!=teo_auto::State::Off) {
      const char *label=nav.state==teo_auto::State::Forward?"Tự hành: tiến":
        nav.state==teo_auto::State::LeftScan?"Tự hành: quét trái":
        nav.state==teo_auto::State::RightScan?"Tự hành: quét phải":
        nav.state==teo_auto::State::Turn?"Tự hành: đổi hướng":
        (nav.state==teo_auto::State::Wait || nav.state==teo_auto::State::Think || nav.state==teo_auto::State::Recovery)?"Tự hành: đang suy nghĩ":"Tự hành: kiểm tra đường";
      ESP_LOGI("TeoAuto","state=%s left=%d center=%d right=%d servo=%d",
        teo_auto::Name(nav.state),nav.left,nav.center,nav.right,angle.load());
      TeoFace::Priority(label,1200);
    }
    using teo_auto::Output;
    if(output==Output::Abort || (autonomous && (!hardware_ok || halted || button_down || !sensor))){
      TeoMotor::Stop();
      TeoFace::Priority("Tự hành dừng – đường/cảm biến không an toàn",3500);
    } else if(TeoMotor::AutoEnabled()) {
      bool ok=true;
      if(output==Output::Brake) TeoMotor::AutoBrake();
      else if(output==Output::LeftServo || output==Output::RightServo || output==Output::CenterServo){
        TeoMotor::AutoBrake();
        auto_scan=true;
        scan=output!=Output::CenterServo;
        ok=Servo(output==Output::LeftServo?30:output==Output::RightServo?150:90);
        range.Invalid();side_sample=-1;side_count=0;side_stamp=-1;
      } else if(output==Output::Forward || output==Output::TurnLeft || output==Output::TurnRight || output==Output::Reverse) {
        ok=TeoMotor::AutoDrive(output==Output::Forward?0:output==Output::Reverse?2:output==Output::TurnLeft?-1:1,nav_epoch,int(nav.reverse_ms));
      }
      if(!ok){
        if(TeoFull::HardMotionBlock()) TeoMotor::Stop();
        else {TeoMotor::AutoBrake();nav.Recover(now);}
      }
    }
    if (autonomous)scan_request=0;
    if (!autonomous && scan_request.exchange(0) && sensor && TeoMotor::Idle()) {
      scan = true;
      step = 0;
      turn = now;
      Servo(30);
    }
    if (!autonomous && scan && (!sensor || !TeoMotor::Idle()))
      scan = false;
    if (!autonomous && scan && now - turn >= 500) {
      step++;
      Servo(step == 1 ? 90 : step == 2 ? 150 : 90);
      if (step >= 3)
        scan = false;
      turn = now;
    }
    if (now - last_view >= (now-servo_at.load()<350?200:80)) {
      last_view = now;
      TeoFace::Telemetry(angle, distance, !range.Allowed(now, centered), online,
                         moving);
    }
    if (now - last_ram >= 30000) {
      last_ram = now;
      LogRam();
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}
} // namespace
namespace TeoFull {
void Init() {
  static bool initialized = false;
  if (initialized)
    return;
  initialized = true;
  static_assert(teo_full::PinUnique());
  gpio_config_t c = {};
  c.pin_bit_mask = 1ULL << 38;
  c.mode = GPIO_MODE_INPUT;
  c.pull_up_en = GPIO_PULLUP_ENABLE;
  bool ok = gpio_config(&c) == ESP_OK;
  c = {};
  c.pin_bit_mask = 1ULL << 39;
  c.mode = GPIO_MODE_OUTPUT;
  ok = (gpio_config(&c) == ESP_OK) && ok;
  gpio_set_level(GPIO_NUM_39, 0);
  c = {};
  c.pin_bit_mask = 1ULL << 40;
  c.mode = GPIO_MODE_INPUT;
  c.intr_type = GPIO_INTR_ANYEDGE;
  c.pull_down_en = GPIO_PULLDOWN_ENABLE;
  ok = (gpio_config(&c) == ESP_OK) && ok;
  const auto isr = gpio_install_isr_service(0);
  ok = (isr == ESP_OK || isr == ESP_ERR_INVALID_STATE) && ok;
  ok = (gpio_isr_handler_add(GPIO_NUM_40, Echo, nullptr) == ESP_OK) && ok;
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
  servo_ready =
      ledc_timer_config(&t) == ESP_OK && ledc_channel_config(&ch) == ESP_OK;
  hardware_ok = ok && servo_ready;
  if (hardware_ok) {
    gpio_intr_enable(GPIO_NUM_40);
    Servo(90);
  } else
    ESP_LOGE("TeoSensor", "GPIO/ISR/servo init failed; motor blocked");
  if (xTaskCreate(Hardware, "teo_button_range", 4096, nullptr, 5, nullptr) !=
      pdPASS) {
    hardware_ok = false;
    TeoMotor::Stop();
    ESP_LOGE("TeoSensor", "Hardware task unavailable; fail closed");
  }
  if (xTaskCreate(Console, "teo_serial", 4096, nullptr, 2, nullptr) != pdPASS)
    ESP_LOGE("TeoFull", "Serial diagnostics unavailable");
  ESP_LOGI("TeoSensor", "Boot enabled TRIG39 ECHO40 servo21=90; <=10cm stops; "
                        "clear1s; idle200ms/moving60ms; stale350ms");
}
bool Halted() { return halted; }
bool BlocksConversation() { return false; }
void AiOnline(bool on) { online = on; }
const char *MotionBlock() {
  if (button_down)
    return "nut_vat_ly_dang_nhan";
  if (halted)
    return "dung_khan_cap_vat_ly";
  if (!hardware_ok)
    return "loi_phan_cung_cam_bien_servo";
  if (!sensor || scan || angle != 90 ||
      Now() - servo_at.load() < teo_sensor::SettleMs)
    return "cam_bien_chua_san_sang";
  if (!measured || Now() < measured.load() || Now() - measured.load() > teo_sensor::StaleMs ||
      distance < 0 || raw_distance < 0)
    return "ECHO_khong_hop_le";
  if (range_block != int(teo_sensor::Block::Clear) ||
      distance <= teo_sensor::StopCm || raw_distance <= teo_sensor::StopCm)
    return "vat_can_hoac_cho_thong_thoang_1s";
  return nullptr;
}
bool FrontNear(int threshold) { return distance<=threshold || raw_distance<=threshold; }
bool StartAutoLocal(){return StartAuto();}
int Distance(){return distance.load();}
bool HardMotionBlock() {return button_down || halted || !hardware_ok || !sensor;}
bool MotionAllowed() { return MotionBlock() == nullptr; }
void StateChanged(int state) {
  TeoFace::State(state == kDeviceStateListening    ? TeoFace::Listening
                 : state == kDeviceStateSpeaking   ? TeoFace::Speaking
                 : state == kDeviceStateConnecting ? TeoFace::Thinking
                                                   : TeoFace::Idle);
}
void AudioFailure(const char *reason) noexcept {
  TeoMotor::Stop();
  ESP_LOGE("TeoAudio", "%s", reason);
  try {
    TeoFace::Priority(reason, 5000);
    if (!halted)
      Application::GetInstance().Schedule([]() {
        auto &app = Application::GetInstance();
        app.PauseForMaintenance();
        app.StartListening();
      });
  } catch (...) {
    ESP_LOGE("TeoAudio", "No RAM for error display; motor stopped");
  }
}
void DacWritten(size_t n) { dac += n; }
size_t DacCount() { return dac; }
std::string Status() {
  char b[224];
  const char *block = MotionBlock();
  snprintf(b, sizeof(b), "TÈO v2.0.2 | HC:%dcm servo:%d | %s | AI:%s | I2S:%u",
           distance.load(), angle.load(), block ? block : "Cảm biến thông thoáng",
           online ? "online" : "offline", unsigned(dac.load()));
  char counts[112];
  snprintf(counts,sizeof(counts)," | ECHO valid=%u timeout=%u invalid=%u age=%lldms",
    echo_valid.load(),echo_timeouts.load(),echo_invalid.load(),static_cast<long long>(measured?Now()-measured.load():-1));
  return std::string(b)+" | "+AutoStatus()+counts;
}
void Observe(const std::string &text) {
  const auto s = teo::Normalize(text);
  if(s=="bật điều khiển wifi"||s=="bật điều khiển wi-fi"||s=="bật điều khiển wi fi"){Application::GetInstance().Schedule([](){TeoWeb::Enable();});return;}
  if(s=="tắt điều khiển wifi"||s=="tắt điều khiển wi-fi"||s=="tắt điều khiển wi fi"){Application::GetInstance().Schedule([](){TeoWeb::Disable();});return;}
  if(s=="đi khám phá" || s=="bật tự hành" || s=="tiếp tục tự hành" || s=="cho phép tiếp tục"){
    if(StartAuto())TeoFace::Priority("Đã bật tự hành",2000);
    return;
  }
  if(s=="kiểm tra khoảng cách" || s=="khoảng cách" || s=="trạng thái robot"){
    auto status=Status();ESP_LOGI("TeoSensor","%s",status.c_str());TeoFace::Priority(status.c_str(),3000);return;
  }
  if (TeoMotor::AutoEnabled() || !TeoMotor::Idle())
    return;
  if (s == "servo quay trái" || s == "servo trái") {
    scan = false;
    TeoMotor::Stop();
    Servo(30);
  } else if (s == "servo quay phải" || s == "servo phải") {
    scan = false;
    TeoMotor::Stop();
    Servo(150);
  } else if (s == "servo về giữa" || s == "servo giữa") {
    scan = false;
    TeoMotor::Stop();
    Servo(90);
  }
}
void RegisterTools() {
  auto &m = McpServer::GetInstance();
  m.AddTool("self.auto.start","Tự hành chỉ bắt đầu từ STT trực tiếp: bật tự hành/đi khám phá/tiếp tục tự hành; tool chỉ xác nhận, không tự cấp quyền.",
    PropertyList(),[](const PropertyList&)->ReturnValue{return AutoStatus();});
  m.AddTool("self.auto.stop","Dừng tự hành ngay và xóa quyền chạy; phải được phép lại.",
    PropertyList(),[](const PropertyList&)->ReturnValue{TeoMotor::Stop();return AutoStatus();});
  m.AddTool("self.auto.status","Trạng thái tự hành và quét.",PropertyList(),
    [](const PropertyList&)->ReturnValue{return AutoStatus();});
  m.AddTool("self.teo.status",
            "Trạng thái thực cảm biến/servo/khóa/I2S. Không có encoder hoặc "
            "phản hồi vị trí servo.",
            PropertyList(),
            [](const PropertyList &) -> ReturnValue { return Status(); });
  m.AddTool("self.servo.move",
            "Servo GPIO21:30 trái,90 giữa,150 phải theo mapping phần mềm; cần "
            "xác nhận chiều lắp thật. Motor phải dừng; nhìn lệch thì bảo vệ "
            "chặn di chuyển.",
            PropertyList({Property("angle", kPropertyTypeInteger, 30, 150)}),
            [](const PropertyList &p) -> ReturnValue {
              if (TeoMotor::AutoEnabled() || !TeoMotor::Idle())
                throw std::runtime_error("Cần dừng motor");
              scan = false;
              TeoMotor::Stop();
              if (!Servo(p["angle"].value<int>()))
                throw std::runtime_error("Lỗi PWM servo");
              return Status();
            });
  m.AddTool("self.sensor.enable",
            "HC-SR04 mặc định bật; ECHO40 phải qua chia áp. Tắt cảm biến vẫn "
            "khóa motor an toàn; không coi mất ECHO là đường thoáng.",
            PropertyList({Property("enabled", kPropertyTypeBoolean)}),
            [](const PropertyList &p) -> ReturnValue {
              TeoMotor::Stop();
              sensor = p["enabled"].value<bool>();
              scan = false;
              range_block = int(teo_sensor::Block::Unknown);
              measured = 0;
              distance = -1;
  raw_distance = -1;
              if (sensor) {
                gpio_intr_enable(GPIO_NUM_40);
                Servo(90);
              } else
                gpio_intr_disable(GPIO_NUM_40);
              return Status();
            });
  m.AddTool("self.sensor.scan",
            "Quét30/90/150 độ khi đã dừng; không tự lái, chỉ mở đường khi về90 "
            "và dữ liệu thông thoáng1giây.",
            PropertyList(), [](const PropertyList &) -> ReturnValue {
              if (TeoMotor::AutoEnabled() || !TeoMotor::Idle() || !sensor)
                throw std::runtime_error("Cần dừng motor và cảm biến bật");
              TeoMotor::Stop();
              scan_request = 1;
              return Status();
            });
}
} // namespace TeoFull
