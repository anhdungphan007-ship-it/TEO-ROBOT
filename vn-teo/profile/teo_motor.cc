#include "teo_motor.h"
#ifndef TEO_HOST_TEST
#include "teo_face.h"
#include "teo_full.h"
#include "teo_audio.h"
#endif
#include "mcp_server.h"
#include "settings.h"
#include "teo_motor_policy.h"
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
#include <cstdlib>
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
teo::NavMode mode = teo::NavMode::Idle;
teo::Sweep sweep;
int choice = 4;
#ifndef TEO_HOST_TEST
enum class Phase { Center, Cruise, Side, Scan };
Phase phase = Phase::Center;
teo::Command pending;
int sector = 4, next_sector = 0, sweep_direction = 1;
int64_t requested_at = 0, scan_after = 0;
#endif
void CancelMotion() {
  mode = teo::NavMode::Idle;
#ifndef TEO_HOST_TEST
  pending = {};
  phase = Phase::Center;
#endif
}

void Low() {
  for (int p : pins)
    gpio_set_level(static_cast<gpio_num_t>(p), 0);
}
void Write() {
  if (engine.fault) return;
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
    engine.armed = false;
    stop_reason = "LEDC error";
    engine.Stop(Now());
    for (int i = 0; i < 4; i++)
      ledc_stop(LEDC_LOW_SPEED_MODE, static_cast<ledc_channel_t>(i), 0);
    Low();
  }
}
#ifndef TEO_HOST_TEST
bool Look(int index, int64_t now) {
  requested_at = now;
  sector = index;
  return TeoFull::Point(index);
}
bool Prepare(teo::NavMode requested, teo::Command command, int64_t now) {
  if (!ready || !engine.online || !engine.armed || engine.emergency || engine.fault ||
      engine.inhibited || engine.Moving() || mode != teo::NavMode::Idle ||
      TeoFull::Interlock() || !Look(4, now)) return false;
  mode = requested;
  phase = Phase::Center;
  pending = command;
  stop_reason = "kiem_tra_cam_bien";
  if (requested == teo::NavMode::Auto || requested == teo::NavMode::Scan) {
    sweep = {};
    choice = 4;
    next_sector = 0;
    sweep_direction = 1;
  }
  return true;
}
bool Activate(teo::Command command, int64_t now) {
  engine.command = command;
  engine.grant = true;
  engine.grant_until = now;
  if (!engine.Execute(engine.generation, now)) return false;
  motion_started = now;
  stop_reason = "dang_chay";
  return true;
}
void Halt(const char *reason, int64_t now) {
  engine.Stop(now);
  CancelMotion();
  stop_reason = reason;
}
void Navigate(int64_t now) {
  using teo::NavMode;
  if (mode == NavMode::Idle || mode == NavMode::Sleep) return;
  if (const auto block = TeoFull::Interlock()) { Halt(block, now); return; }
  if (!engine.online || engine.fault || engine.emergency || engine.inhibited ||
      TeoFull::SensorFault()) { Halt("lien_dong_hoac_loi_cam_bien", now); return; }
  if (mode == NavMode::Manual && phase == Phase::Cruise && !engine.Moving()) {
    CancelMotion();
    return;
  }
  const auto sample = TeoFull::RangeAt(sector);
  if (phase != Phase::Cruise && (!sample.Fresh(now) || sample.at <= requested_at)) {
    if (now - requested_at > 900) Halt("mat_echo_hoac_du_lieu_cu", now);
    return;
  }
  if (phase == Phase::Scan || phase == Phase::Side) {
    sweep.samples[sector] = sample;
    if (phase == Phase::Scan && sector < 8) {
      if (!Look(sector + 1, now)) Halt("servo_loi", now);
      return;
    }
    if (mode == NavMode::Scan) {
      if (!Look(4, now)) Halt("servo_loi", now);
      else { CancelMotion(); stop_reason = "quet_hoan_tat"; }
      return;
    }
    const int preferred = sweep.Choose(now, 35, choice);
    choice = preferred < 0 && mode == NavMode::Auto ? 4 : preferred;
    if (choice < 0) { Halt("khong_co_hanh_lang", now); return; }
    phase = Phase::Center;
    if (!Look(4, now)) Halt("servo_loi", now);
    return;
  }
  // Motor output is inhibited on side observations. During a straight cruise
  // the sensor stays centered and is sampled continuously, independent of scanning.
  if (!sample.Fresh(now) || sector != 4) { Halt("mat_quan_sat_truoc", now); return; }
  sweep.samples[4] = sample;
  const int cap = teo::SafeDuty(sample, now, engine.speed);
  if (mode == NavMode::Scan) {
    phase = Phase::Scan;
    if (!Look(0, now)) Halt("servo_loi", now);
    return;
  }
  if (cap == 0) {
    if (mode == NavMode::Auto) {
      engine.Stop(now);
      Write();
      mode = NavMode::Avoid;
      phase = Phase::Scan;
      if (!Look(0, now)) Halt("servo_loi", now);
    } else Halt("vat_can_phia_truoc", now);
    return;
  }
  if (phase == Phase::Center) {
    const auto command = mode == NavMode::Manual ? pending : teo::Command{teo::Action::Forward};
    if (mode == NavMode::Manual && cap < engine.speed) { Halt("khoang_cach_khong_du_cho_PWM", now); return; }
    if (!Activate(command, now)) { Halt("motor_tu_choi", now); return; }
    if (mode == NavMode::Avoid) mode = NavMode::Auto;
    phase = Phase::Cruise;
    scan_after = now + std::clamp(sample.cm * 18, 900, 3500);
  }
  if (mode == NavMode::Auto) {
    if (now >= scan_after) {
      engine.Stop(now);
      Write();
      phase = Phase::Side;
      if (next_sector == 4) next_sector += sweep_direction;
      const int look = next_sector;
      if (next_sector == 0) sweep_direction = 1;
      else if (next_sector == 8) sweep_direction = -1;
      next_sector += sweep_direction;
      if (!Look(look, now)) Halt("servo_loi", now);
      return;
    }
    const int actual = std::max(std::abs(engine.left), std::abs(engine.right));
    if (actual > cap) { Halt("giam_PWM_khong_kip_truoc_vat_can", now); return; }
    const int approach = sample.cm < 35 ? 40 : sample.cm < 45 ? 60 :
                         sample.cm < 55 ? 75 : 100;
    const int bounded = std::min(cap, approach);
    engine.Targets();
    engine.target_left = std::min(engine.target_left, bounded);
    engine.target_right = std::min(engine.target_right, bounded);
    const auto &side = sweep.samples[std::clamp(choice, 0, 8)];
    if (choice != 4 && side.Fresh(now, 2500) && side.cm > teo::Clearance(cap) + 10) {
      if (choice < 4) engine.target_left = engine.target_left * 2 / 3;
      else engine.target_right = engine.target_right * 2 / 3;
    }
  } else if (cap < std::max({std::abs(engine.left), std::abs(engine.right), engine.speed})) {
    Halt("khoang_cach_khong_du_cho_PWM", now);
  }
}
#endif
void Tick(void *) {
  std::lock_guard<std::mutex> lock(mu);
  auto now = Now();
#ifndef TEO_HOST_TEST
  if (engine.diagnostic)
    if (auto reason = TeoFull::MotionBlock()) Halt(reason, now);
#endif
  if (engine.Moving() && now >= engine.deadline) stop_reason = "deadline";
  engine.Tick(now);
#ifndef TEO_HOST_TEST
  Navigate(now);
#endif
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
  if ((engine.Moving() && now - last_log >= 1000) ||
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
  const char *lock = engine.fault ? "loi_driver_PWM" :
      engine.emergency ? "dung_khan_cap_giong_noi" :
      engine.inhibited ? "dang_bao_tri_hoac_kiem_thu" :
      !engine.online ? "mat_phien_AI" : nullptr;
#ifndef TEO_HOST_TEST
  if (!lock) lock = TeoFull::MotionBlock();
#endif
  if (!lock) lock = engine.armed ? "da_mo_khoa" : "khoa_dieu_khien";
  return std::string(b) + "\nKhóa hiện tại: " + lock +
         "\nLần PWM hoàn tất: " + std::to_string(last_run_ms) +
         " ms; " + last_run_stop;
}
} // namespace
namespace TeoMotor {
bool Idle() {
  std::lock_guard<std::mutex> lock(mu);
  return !engine.Moving() && !engine.inhibited && mode == teo::NavMode::Idle;
}
bool BeginMaintenance(int owner) {
  std::lock_guard<std::mutex> lock(mu);
  if (maintenance_owner)
    return false;
  maintenance_owner = owner;
  engine.inhibited = true;
  CancelMotion();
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
  CancelMotion();
  engine.Session(open, Now());
  if (ready)
    Write();
}
void ResetEmergency() {
  std::lock_guard<std::mutex> lock(mu);
  if (!engine.emergency) return;
  engine.emergency = false;
  CancelMotion();
  engine.Stop(Now());
  if (ready) Write();
}
void PhysicalStop() {
  std::lock_guard<std::mutex> lock(mu);
  engine.emergency = engine.emergency || engine.Moving() || mode != teo::NavMode::Idle;
  CancelMotion();
  engine.Stop(Now());
  stop_reason = "nut_GPIO38";
  if (ready) Write();
}
void Stop() {
  std::lock_guard<std::mutex> lock(mu);
  CancelMotion();
  if (engine.Moving())
    stop_reason = "stop command/button/obstacle";
  engine.Stop(Now());
  if (ready)
    Write();
}
bool StartSerialDiagnostic(bool left_motor, int duty, int hz) {
  return StartSerialDiagnostic(left_motor, !left_motor, false, duty, hz);
}
bool StartSerialDiagnostic(bool left_motor, bool right_motor, bool reverse,
                           int duty, int hz, int duration_ms, bool high_confirmed) {
  std::lock_guard<std::mutex> lock(mu);
#ifndef TEO_HOST_TEST
  if (!TeoFull::MotionAllowed())
    return false;
#endif
  const auto now = Now();
  if ((hz != 500 && hz != 1000 && hz != 5000 && hz != 15000) ||
      !ready || mode != teo::NavMode::Idle || !engine.StartDiagnostic(left_motor, right_motor, reverse, duty, now, duration_ms, high_confirmed))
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
    const char *block = nullptr;
#ifndef TEO_HOST_TEST
    block = TeoFull::MotionBlock();
#endif
    const bool stopping = action == teo::Action::Stop || action == teo::Action::Emergency ||
                          action == teo::Action::Lock;
    if (stopping) {
      CancelMotion();
      stop_reason = action == teo::Action::Emergency ? "dung_khan_cap_giong_noi" : "voice stop";
    }
    bool allowed = stopping || action == teo::Action::Status ||
        (ready && !engine.emergency && !engine.fault && !engine.inhibited &&
         (engine.armed || action == teo::Action::Unlock));
    const bool was_moving = engine.Moving();
    bool executed = stopping;
    if (parsed && engine.grant && allowed) {
#ifndef TEO_HOST_TEST
      using teo::Action;
      using teo::NavMode;
      if (action == Action::Forward || action == Action::Backward || action == Action::Left ||
          action == Action::Right || action == Action::TestLeft || action == Action::TestRight ||
          action == Action::Auto || action == Action::Scan) {
        const auto next = action == Action::Auto ? NavMode::Auto :
                          action == Action::Scan ? NavMode::Scan : NavMode::Manual;
        if (next == NavMode::Auto && mode == NavMode::Idle && !engine.Moving()) engine.speed = 40;
        executed = Prepare(next, engine.command, now);
        engine.InvalidateGrant();
      } else if (action == Action::Sleep || action == Action::Wake) {
        engine.Stop(now);
        CancelMotion();
        mode = action == Action::Sleep ? NavMode::Sleep : NavMode::Idle;
        executed = true;
      } else {
        const bool speed = action == Action::Speed || action == Action::Faster || action == Action::Slower;
        int requested = action == Action::Speed ? engine.command.speed :
                        action == Action::Faster ? (engine.speed < 40 ? 40 : engine.speed < 75 ? 75 : 100) :
                        (engine.speed > 75 ? 75 : 40);
        const bool safe = !TeoFull::Interlock() &&
             (!speed || mode != NavMode::Manual || !engine.Moving() ||
              teo::SafeDuty(TeoFull::RangeAt(4), now, requested) >= requested);
        executed = engine.Execute(engine.generation, now, safe);
        if (!safe && speed) block = "khoang_cach_khong_du_cho_PWM";
      }
#else
      executed = engine.Execute(engine.generation, now, !block);
#endif
    }
    if (!parsed && fresh)
      last_reject = "cau_lenh_chua_ho_tro";
    if (parsed && !executed)
      last_reject = !ready || engine.fault ? "loi_driver_PWM" :
                    engine.emergency ? "dung_khan_cap_giong_noi" :
                    engine.inhibited ? "dang_bao_tri_hoac_kiem_thu" :
                    block ? block :
                    !engine.armed && action != teo::Action::Unlock ? "khoa_dieu_khien" :
                    "lenh_bi_tu_choi";
    if (executed && !was_moving && engine.Moving()) {
      motion_started = now;
      ESP_LOGI("TeoMotor", "Voice target=%d/%d duty%%, %d Hz, duration=%lld ms",
               engine.target_left, engine.target_right, pwm_hz,
               static_cast<long long>(engine.deadline == INT64_MAX ? -1 : engine.deadline - engine.dead_until));
    }
    if (executed) last_reject = "";
    if (action == teo::Action::Unlock || action == teo::Action::Lock || action == teo::Action::Emergency)
      ESP_LOGI("TeoMotor", "Lock action=%d accepted=%d armed=%d emergency=%d reason=%s",
               int(action), executed, engine.armed, engine.emergency, last_reject);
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
MotionView Snapshot() {
  std::lock_guard<std::mutex> lock(mu);
  return {engine.emergency ? teo::NavMode::Emergency : mode, sweep, engine.speed,
          engine.left, engine.right, choice, engine.deadline == INT64_MAX ? -1 :
          std::max<int64_t>(0, engine.deadline - Now()), !engine.armed || engine.fault || engine.emergency,
          engine.online, stop_reason};
}
bool StartNavigation(bool only_scan) {
#ifndef TEO_HOST_TEST
  std::lock_guard<std::mutex> lock(mu);
  if (!only_scan && mode == teo::NavMode::Idle && !engine.Moving()) engine.speed = 40;
  return Prepare(only_scan ? teo::NavMode::Scan : teo::NavMode::Auto, {}, Now());
#else
  (void)only_scan;
  return false;
#endif
}
void RegisterTools() {
  auto &m = McpServer::GetInstance();
  m.AddTool("self.motor.execute",
            "Thực thi đúng lệnh motor vừa nhận qua STT: tiến, lùi, quay "
            "trái/phải, mở/khóa motor, dừng khẩn cấp, tốc độ 1/2/3 (40/75/100%), thời gian hoặc liên tục. Xác nhận mở khóa chỉ khi trạng thái là da_mo_khoa. "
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
