#include "teo_motor.h"
#ifndef TEO_HOST_TEST
#include "teo_face.h"
#include "teo_full.h"
#include "teo_audio.h"
#endif
#include "mcp_server.h"
#include "settings.h"
#include "teo_motor_policy.h"
#include "teo_avoid.h"
#include <driver/gpio.h>
#include <driver/ledc.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#ifndef TEO_HOST_TEST
#include <esp_heap_caps.h>
#include <esp_psram.h>
#endif
#include <cstdio>
#include <mutex>
namespace {
std::mutex mu;
teo::Engine engine;
esp_timer_handle_t timer = nullptr;
bool ready = false;
int maintenance_owner = 0;
const char *last_reject = "";
int64_t Now() { return esp_timer_get_time() / 1000; }
const int pins[] = {4, 5, 6, 7};
constexpr int pwm_hz = 500;
constexpr int pwm_max = 1023;
int diagnostic_hz = pwm_hz;
int64_t motion_started = 0;
int64_t last_run_ms = 0;
const char *last_run_stop = "chua_chay";
const char *stop_reason = "idle";
void Low() {
  for (int p : pins)
    gpio_set_level(static_cast<gpio_num_t>(p), 0);
}
void Write() {
  int values[] = {std::max(engine.left, 0), std::max(-engine.left, 0),
                  std::max(engine.right, 0), std::max(-engine.right, 0)};
  bool failed = false;
  // Clear inactive legs first, before enabling the opposite legs.
  for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i < 4; i++)
      if ((values[i] == 0) == (pass == 0)) {
        auto ch = static_cast<ledc_channel_t>(i);
        if (ledc_set_duty(LEDC_LOW_SPEED_MODE, ch, values[i] * pwm_max / 100) !=
                ESP_OK ||
            ledc_update_duty(LEDC_LOW_SPEED_MODE, ch) != ESP_OK)
          failed = true;
      }
  if (!engine.diagnostic && diagnostic_hz != pwm_hz) {
    diagnostic_hz = pwm_hz;
    if (ledc_set_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_0, pwm_hz) != ESP_OK)
      failed = true;
  }
  if (failed) {
    engine.fault = true;
    stop_reason = "LEDC error";
    engine.Stop(Now());
    for (int i = 0; i < 4; i++)
      ledc_stop(LEDC_LOW_SPEED_MODE, static_cast<ledc_channel_t>(i), 0);
    Low();
  }
}
void Tick(void *) {
  std::lock_guard<std::mutex> lock(mu);
  auto now = Now();
#ifndef TEO_HOST_TEST
  if (engine.diagnostic &&
      !TeoFull::MotionAllowed()) {
    stop_reason = "diagnostic safety interlock";
    engine.Stop(now);
  }
#endif
  if (engine.Moving() && now >= engine.deadline)
    stop_reason = "deadline";
  engine.Tick(now);
  Write();
  static int64_t last_log = 0;
  static bool was_moving = false;
  if (!engine.Moving() && motion_started) {
    last_run_ms = now - motion_started;
    last_run_stop = stop_reason;
    ESP_LOGI("TeoMotor", "Stop after %lld ms: %s",
             static_cast<long long>(now - motion_started), stop_reason);
    motion_started = 0;
  }
  if ((engine.Moving() && now - last_log >= 100) ||
      (!engine.Moving() && was_moving)) {
    ESP_LOGI(
        "TeoMotor",
        "PWM applied left=%d right=%d remaining=%lldms fault=%d inhibited=%d; "
        "no encoder",
        engine.left, engine.right,
        static_cast<long long>(engine.deadline == INT64_MAX ? -1 : std::max<int64_t>(0, engine.deadline - now)),
        engine.fault, engine.inhibited);
    ESP_LOGI("TeoMotor", "LEDC registers GPIO4=%u GPIO5=%u GPIO6=%u GPIO7=%u",
             unsigned(ledc_get_duty(LEDC_LOW_SPEED_MODE, static_cast<ledc_channel_t>(0))),
             unsigned(ledc_get_duty(LEDC_LOW_SPEED_MODE, static_cast<ledc_channel_t>(1))),
             unsigned(ledc_get_duty(LEDC_LOW_SPEED_MODE, static_cast<ledc_channel_t>(2))),
             unsigned(ledc_get_duty(LEDC_LOW_SPEED_MODE, static_cast<ledc_channel_t>(3))));
    last_log = now;
  }
  was_moving = engine.Moving();
}
void Disconnect(void *, esp_event_base_t, int32_t, void *) {
  TeoMotor::Session(false);
}
std::string StatusLocked() {
  const char *state =
      engine.fault ? "Lỗi driver"
      : engine.Moving()
          ? (engine.active_action == teo::Action::Forward    ? "PWM tiến ↑"
             : engine.active_action == teo::Action::Backward ? "PWM lùi ↓"
             : engine.active_action == teo::Action::Left     ? "PWM trái ←"
                                                             : "PWM phải →")
          : "Đã dừng";
  char b[320];
  snprintf(
      b, sizeof(b),
      "%s\nPWM %d/%d %lldms\nTốc độ đặt:%d%%; chỉ xác nhận PWM, chưa có "
      "encoder",
      (last_reject[0] ? last_reject : state), engine.left, engine.right,
      static_cast<long long>(engine.deadline == INT64_MAX ? -1 : std::max<int64_t>(0, engine.deadline - Now())),
      engine.speed);
  return std::string(b) + (engine.auto_enabled ? "\nAUTO_AVOID" : "\nMANUAL") + (engine.voice_armed ? "\nMotor giọng nói đã mở khóa" : "\nMotor giọng nói đang khóa") + "\nLần PWM hoàn tất: " + std::to_string(last_run_ms) +
         " ms; " + last_run_stop;
}
} // namespace
namespace TeoMotor {
bool Idle() {
  std::lock_guard<std::mutex> lock(mu);
  return !engine.Moving() && !engine.inhibited;
}
bool BeginMaintenance(int owner) {
  std::lock_guard<std::mutex> lock(mu);
  if (maintenance_owner)
    return false;
  maintenance_owner = owner;
  engine.inhibited = true;
  stop_reason = "maintenance";
  engine.Stop(Now());
  if (ready)
    Write();
  return true;
}
void EndMaintenance(int owner) {
  std::lock_guard<std::mutex> lock(mu);
  if (maintenance_owner != owner)
    return;
  maintenance_owner = 0;
  engine.inhibited = false;
  engine.Stop(Now());
  if (ready)
    Write();
}
void Init() {
  std::lock_guard<std::mutex> lock(mu);
  if (ready)
    return;
  Low();
#ifndef TEO_HOST_TEST
  ESP_LOGI("TeoMotor", "PSRAM bytes=%u internal free=%u largest=%u",
           static_cast<unsigned>(esp_psram_get_size()),
           static_cast<unsigned>(
               heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
           static_cast<unsigned>(heap_caps_get_largest_free_block(
               MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)));
#endif
  Settings s("teo_motor_v11", false);
  engine.trim_left = std::clamp<int>(s.GetInt("trim_left", 100), 50, 100);
  engine.trim_right = std::clamp<int>(s.GetInt("trim_right", 100), 50, 100);
  engine.invert_left = s.GetInt("invert_left", 0) != 0;
  engine.invert_right = s.GetInt("invert_right", 0) != 0;
  ledc_timer_config_t t = {};
  t.speed_mode = LEDC_LOW_SPEED_MODE;
  t.duty_resolution = LEDC_TIMER_10_BIT;
  t.timer_num = LEDC_TIMER_0;
  t.freq_hz = pwm_hz;
  t.clk_cfg = LEDC_AUTO_CLK;
  esp_err_t err = ledc_timer_config(&t);
  for (int i = 0; i < 4 && err == ESP_OK; i++) {
    ledc_channel_config_t c = {};
    c.gpio_num = pins[i];
    c.speed_mode = LEDC_LOW_SPEED_MODE;
    c.channel = static_cast<ledc_channel_t>(i);
    c.timer_sel = LEDC_TIMER_0;
    c.duty = 0;
    err = ledc_channel_config(&c);
  }
  if (err == ESP_OK) {
    esp_timer_create_args_t args = {};
    args.callback = Tick;
    args.name = "teo_motor_safety";
    err = esp_timer_create(&args, &timer);
    if (err == ESP_OK)
      err = esp_timer_start_periodic(timer, 10000);
  }
  if (err == ESP_OK)
    err = esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED,
                                     Disconnect, nullptr);
  if (err == ESP_OK)
    err = esp_event_handler_register(IP_EVENT, IP_EVENT_STA_LOST_IP, Disconnect,
                                     nullptr);
  engine.fault = err != ESP_OK;
  ready = true;
  ESP_LOGI("TeoMotor", "LEDC %d Hz, 10 bit, GPIO 4/5/6/7", pwm_hz);
  if (engine.fault) {
    engine.Stop(Now());
    for (int i = 0; i < 4; i++)
      ledc_stop(LEDC_LOW_SPEED_MODE, static_cast<ledc_channel_t>(i), 0);
    Low();
    ESP_LOGE("TeoMotor", "Driver initialization failed: %s",
             esp_err_to_name(err));
  }
}
void Session(bool open) {
  std::lock_guard<std::mutex> lock(mu);
  stop_reason = "AI session transition";
  engine.Session(open, Now());
  if (ready)
    Write();
}
bool AutoEnabled() {
  std::lock_guard<std::mutex> lock(mu);
  return engine.auto_enabled;
}
int RangeTick(int cm, int angle, int64_t measured_at, int64_t servo_at,
              bool guard, bool common_safe, int left_angle, int right_angle) {
  std::lock_guard<std::mutex> lock(mu);
  static teo::Avoid avoid;
  static uint64_t epoch = 0;
  const auto now = Now();
  if (epoch != engine.stop_epoch || !engine.Moving()) {
    avoid = {};
    epoch = engine.stop_epoch;
  }
  if (!engine.Moving()) return -1;
  const auto stop = [&]() {
    stop_reason = "obstacle / stale range / safety";
    engine.Stop(now);
    Write();
    return 90;
  };
  if (!common_safe) return stop();
  const auto threshold = teo::Avoid::Threshold(engine.speed);
  const bool active = engine.auto_enabled && !engine.diagnostic &&
                      engine.active_action == teo::Action::Forward;
  if (!active) {
    if ((guard || engine.auto_enabled) &&
        (engine.active_action == teo::Action::Forward || engine.diagnostic) &&
        (cm < threshold || now - measured_at > 350 ||
         angle != 90 || measured_at < servo_at + 200))
      return stop();
    return -1;
  }
  const bool stopped = !engine.left && !engine.right;
  const auto step = avoid.Tick(now, {cm, angle, measured_at, servo_at}, threshold,
                               stopped, left_angle, right_angle);
  using Step = teo::Avoid::Step;
  if (step == Step::Stop) return stop();
  if (step == Step::Forward) {
    engine.auto_suspended = false;
    engine.RefreshTargets();
    return -1;
  }
  if (step == Step::Hold) return -1;
  engine.auto_suspended = true;
  int next = 90;
  if (step == Step::TurnLeft || step == Step::TurnRight) {
    const int sign = step == Step::TurnLeft ? -1 : 1;
    engine.target_left = sign * (engine.invert_left ? -40 : 40) * engine.trim_left / 100;
    engine.target_right = -sign * (engine.invert_right ? -40 : 40) * engine.trim_right / 100;
    engine.dead_until = std::max(engine.dead_until, now + 150);
    avoid.entered = now + 150;
    next = -1;
  } else {
    engine.target_left = engine.target_right = 0;
    if (step == Step::LookLeft || step == Step::AimLeft) next = left_angle;
    if (step == Step::LookRight || step == Step::AimRight) next = right_angle;
  }
  ESP_LOGI("TeoAvoid", "step=%d range=%d left=%d right=%d threshold=%d PWM=%d",
           int(step), cm, avoid.left, avoid.right, threshold, engine.speed);
  return next;
}
void Stop() {
  std::lock_guard<std::mutex> lock(mu);
  if (engine.Moving())
    stop_reason = "stop command/button/obstacle";
  engine.voice_armed = false;
  engine.Stop(Now());
  if (ready)
    Write();
}
bool StartSerialDiagnostic(bool left_motor, int duty, int hz) {
  return StartSerialDiagnostic(left_motor, !left_motor, false, duty, hz);
}
bool StartSerialDiagnostic(bool left_motor, bool right_motor, bool reverse,
                           int duty, int hz, int duration_ms) {
  std::lock_guard<std::mutex> lock(mu);
#ifndef TEO_HOST_TEST
  if (!TeoFull::MotionAllowed())
    return false;
#endif
  const auto now = Now();
  if ((hz != 500 && hz != 1000 && hz != 5000 && hz != 15000) ||
      !ready || !engine.StartDiagnostic(left_motor, right_motor, reverse, duty, now, duration_ms))
    return false;
  if (ledc_set_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_0, hz) != ESP_OK) {
    engine.Stop(now);
    Write();
    return false;
  }
  diagnostic_hz = hz;
  const unsigned configured = ledc_get_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_0);
  if (!configured) {
    engine.Stop(now);
    Write();
    return false;
  }
  motion_started = now;
  ESP_LOGI("TeoMotor", "Serial left=%d right=%d reverse=%d duty=%d%% (%d/1023), %u Hz LEDC readback, pulse=%d ms",
           left_motor, right_motor, reverse, duty, duty * pwm_max / 100, configured, duration_ms);
  return true;
}
void Listen(bool on) {
  std::lock_guard<std::mutex> lock(mu);
  engine.Listen(on, Now());
}
void Vad(bool speaking) {
  static bool active = false;
  std::lock_guard<std::mutex> lock(mu);
  if (speaking) {
    if (!active)
      engine.Vad(Now());
    else
      engine.RefreshVad(Now());
  }
  active = speaking;
}
void Stt(const std::string &text) {
  [[maybe_unused]] bool fresh = false;
  [[maybe_unused]] bool service_turn = false;
  [[maybe_unused]] bool report_reject = false;
  {
    std::lock_guard<std::mutex> lock(mu);
    auto now = Now();
    fresh = engine.Fresh(now);
    service_turn =
        engine.online && !engine.seen && now >= engine.quiet_until &&
        (engine.listening || (engine.turn_end && now <= engine.turn_end));
    last_reject = engine.RejectReason(now);
    bool parsed = engine.Stt(text, now);
    const auto action = parsed ? engine.command.action : teo::Action::None;
    const bool moves = action == teo::Action::Forward || action == teo::Action::Backward ||
        action == teo::Action::Left || action == teo::Action::Right ||
        action == teo::Action::AutoGo || action == teo::Action::TestLeft ||
        action == teo::Action::TestRight;
    bool allowed = !moves || engine.voice_armed;
#ifndef TEO_HOST_TEST
    allowed = allowed && (!moves || TeoFull::MotionAllowed());
#endif
    [[maybe_unused]] bool executed = false;
    if (action == teo::Action::Disarm) {
      engine.voice_armed = false;
      engine.Stop(now);
      executed = true;
    } else if (action == teo::Action::Arm) {
      bool safe = engine.online && !engine.fault && !engine.inhibited && !engine.Moving();
#ifndef TEO_HOST_TEST
      safe = safe && TeoFull::ArmVoiceMotor();
#endif
      engine.voice_armed = safe;
      engine.InvalidateGrant();
      executed = safe;
      allowed = safe;
    } else if (parsed && engine.grant && allowed) {
      executed = engine.Execute(engine.generation, now);
    }
    if (!parsed && fresh)
      last_reject = "cau_lenh_chua_ho_tro";
    if (parsed && !executed && engine.command.action != teo::Action::Stop)
      last_reject = !allowed           ? (moves && !engine.voice_armed ? "noi_mo_khoa_motor" : "khoa_nut_nhac_cam_bien")
                    : engine.fault     ? "loi_driver_PWM"
                    : engine.inhibited ? "dang_kiem_thu"
                                       : "lenh_bi_tu_choi";
    if (executed && engine.Moving()) {
      motion_started = now;
      ESP_LOGI("TeoMotor", "Voice target=%d/%d duty%%, %d Hz, duration=%lld ms",
               engine.target_left, engine.target_right, pwm_hz,
               static_cast<long long>(engine.deadline == INT64_MAX ? -1 : engine.deadline - now));
    }
    if (parsed && engine.command.action == teo::Action::Stop)
      stop_reason = "voice stop";
    if (executed || (parsed && engine.command.action == teo::Action::Stop))
      last_reject = "";
    if (ready)
      Write();
    report_reject = last_reject[0] != 0;
    ESP_LOGI("TeoMotor",
             "STT parsed=%d accepted=%d allowed=%d online=%d listen=%d vad=%d "
             "inhibit=%d fault=%d PWM=%d/%d reason=%s; no encoder",
             parsed, executed, allowed, engine.online, engine.listening,
             engine.vad, engine.inhibited, engine.fault, engine.left,
             engine.right, last_reject);
  }
#ifndef TEO_HOST_TEST
  if (report_reject && teo::Parse(text).action != teo::Action::None)
    TeoFace::Priority(Status().c_str(), 5000);
  if (service_turn)
    TeoAudio::ObserveStt(text);
  if (fresh)
    TeoFull::Observe(text);
#endif
}
void Speaker() {
  std::lock_guard<std::mutex> lock(mu);
  engine.Speaker(Now());
}
uint64_t Ticket() {
  std::lock_guard<std::mutex> lock(mu);
  return engine.generation;
}
bool ValidTicket(uint64_t t) {
  std::lock_guard<std::mutex> lock(mu);
  return t == engine.generation;
}
std::string Status() {
  std::lock_guard<std::mutex> lock(mu);
  return StatusLocked();
}
void RegisterTools() {
  auto &m = McpServer::GetInstance();
  m.AddTool("self.motor.execute",
            "Thực thi đúng lệnh motor vừa nhận qua STT: tiến, lùi, quay "
            "trái/phải, mở khóa motor, khóa motor, nhanh/chậm hơn, tốc độ 1/2/3 (40/75/100%), thời gian tối đa 10 giây. "
            "Lệnh motor đã được xử lý trực tiếp từ STT mới; tool chỉ đọc xác "
            "nhận PWM thực, tránh quyền MCP bị hết hạn khi AI nói; không tự "
            "suy diễn hoặc thử lại khi bị từ chối. Không có encoder.",
            PropertyList(), [](const PropertyList &) -> ReturnValue {
              return std::string("Đọc kết quả lệnh STT đã xử lý tại robot; MCP "
                                 "không tự tạo lệnh mới. ") +
                     Status();
            });
  m.AddTool("self.motor.stop", "Dừng motor ngay; xóa mọi quyền chạy đang chờ.",
            PropertyList(), [](const PropertyList &) -> ReturnValue {
              Stop();
              return Status();
            });
  m.AddTool("self.motor.get_status",
            "Trạng thái PWM thực đã xuất, thời gian còn lại, tốc độ đặt; không "
            "xác nhận bánh xe quay.",
            PropertyList(),
            [](const PropertyList &) -> ReturnValue { return Status(); });
}
} // namespace TeoMotor
