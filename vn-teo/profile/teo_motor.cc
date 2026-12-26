#include "teo_motor.h"
#ifndef TEO_HOST_TEST
#include "teo_face.h"
#include "teo_full.h"
#include "teo_audio.h"
#endif
#include "mcp_server.h"
#include "settings.h"
#include "teo_motor_policy.h"
#include "teo_auto_policy.h"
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
#include <charconv>
#include <cstdio>
#include <mutex>
namespace {
std::mutex mu;
teo::Engine engine;
esp_timer_handle_t timer = nullptr;
bool ready = false;
bool auto_enabled = false;
bool web_motion = false;
int64_t web_until = 0;
thread_local uint64_t mcp_ticket = 0;
uint64_t stt_result_ticket = 0;
int64_t stt_result_until = 0;
bool stt_result_ok = false;
uint64_t auto_epoch=0;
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
    auto_enabled = false;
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
  if (web_motion && (now >= web_until || !engine.Moving())) {
    web_motion=false; engine.Stop(now); stop_reason="web heartbeat expired";
  }
#ifndef TEO_HOST_TEST
  if (engine.Moving()) {
    if (const char *block = TeoFull::MotionBlock()) {
      stop_reason = block;
      web_motion=false;
      engine.Stop(now);
    }
  }
#endif
  if (engine.Moving() && now >= engine.deadline) {
    web_motion=false;
    stop_reason = "deadline";
  }
#ifndef TEO_HOST_TEST
  if (engine.Moving() && engine.active_action == teo::Action::Forward &&
      TeoFull::FrontNear(auto_enabled?30:engine.speed<=40?30:engine.speed<=75?40:50)) {
    web_motion=false; engine.Stop(now);
    stop_reason = "front brake margin";
  }
#endif
  engine.Tick(now);
  Write();
  static bool was_moving = false;
  if (!engine.Moving() && motion_started) {
    last_run_ms = now - motion_started;
    last_run_stop = stop_reason;
    ESP_LOGI("TeoMotor", "Stop after %lld ms: %s",
             static_cast<long long>(now - motion_started), stop_reason);
    motion_started = 0;
  }
  if (engine.Moving() != was_moving) {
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
  }
  was_moving = engine.Moving();
}
void Disconnect(void *, esp_event_base_t, int32_t, void *) {
  TeoMotor::Stop();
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
  if (!lock) lock = "san_sang";
  return std::string(b) + "\nKhóa hiện tại: " + lock +
         "\nLần PWM hoàn tất: " + std::to_string(last_run_ms) +
         " ms; " + last_run_stop;
}
} // namespace
namespace TeoMotor {
bool Moving(){std::lock_guard<std::mutex> lock(mu);return engine.Moving();}
bool ReadyForCommand(){std::lock_guard<std::mutex> lock(mu);return ready&&engine.online&&!engine.fault&&!engine.emergency&&!engine.inhibited&&!engine.Moving();}
bool Idle() {
  std::lock_guard<std::mutex> lock(mu);
  return !engine.Moving() && !engine.inhibited;
}
bool BeginMaintenance(int owner) {
  std::lock_guard<std::mutex> lock(mu);
  if (maintenance_owner)
    return false;
  auto_enabled = false; web_motion=false;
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
  if (!open) stt_result_ticket=0;
  if (auto_enabled || web_motion || (engine.diagnostic && engine.Moving())) {
    engine.online = open;
    engine.listening = false;
    engine.previous_drive = {};
    engine.Invalidate();
    return;
  }
  stop_reason = "AI session transition";
  engine.Session(open, Now());
  if (ready)
    Write();
}
void ResetEmergency() {
  std::lock_guard<std::mutex> lock(mu);
  if (!engine.emergency) return;
  engine.emergency = false;
  engine.Stop(Now());
  if (ready) Write();
}
void Stop() {
  std::lock_guard<std::mutex> lock(mu);
  auto_enabled = false; web_motion=false;
  if (engine.Moving())
    stop_reason = "stop command/button/obstacle";
  engine.Stop(Now());
  if (ready)
    Write();
}
bool AutoEnable() {
  std::lock_guard<std::mutex> lock(mu);
  if (auto_enabled) return true;
  if (!ready || engine.fault || engine.emergency || engine.inhibited || engine.Moving()) return false;
  engine.Invalidate();
  auto_enabled = true;
  ++auto_epoch;
  return true;
}
bool AutoEnabled() { std::lock_guard<std::mutex> lock(mu); return auto_enabled; }
uint64_t AutoEpoch() { std::lock_guard<std::mutex> lock(mu); return auto_epoch; }
void AutoBrake() {
  std::lock_guard<std::mutex> lock(mu);
  engine.Stop(Now());
  if (ready) Write();
}
bool AutoDrive(int direction) {
  std::lock_guard<std::mutex> lock(mu);
  if (!auto_enabled || !ready || engine.fault || engine.emergency || engine.inhibited) return false;
#ifndef TEO_HOST_TEST
  if (!TeoFull::MotionAllowed() || (direction==0 && TeoFull::FrontNear())) return false;
#endif
  if (engine.Moving()) {
    if (direction!=0 || engine.active_action!=teo::Action::Forward) return false;
    engine.deadline=Now()+teo_auto::PulseMs;
    return true;
  }
  const auto action=direction==0?teo::Action::Forward:direction<0?teo::Action::Left:teo::Action::Right;
  // Bounded local commands use the same signed PWM and dead time, not an AI session grant.
  return engine.Start({action,direction==0?teo_auto::PulseMs:teo_auto::TurnMs,teo_auto::Duty},Now(),true);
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
  if (auto_enabled || (hz != 500 && hz != 1000 && hz != 5000 && hz != 15000) ||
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
bool HandleSerial(std::string_view line) {
  const std::pair<std::string_view, teo::Action> moves[] = {
      {"TEO_MOTOR_FORWARD", teo::Action::Forward},
      {"TEO_MOTOR_BACKWARD", teo::Action::Backward},
      {"TEO_MOTOR_LEFT", teo::Action::Left},
      {"TEO_MOTOR_RIGHT", teo::Action::Right}};
  const auto split = line.find(' ');
  for (const auto &[name, action] : moves) {
    if (line.substr(0, split) != name) continue;
    int duty = 40;
    int64_t duration = (action==teo::Action::Left || action==teo::Action::Right)?1000:2000;
    if (split != std::string_view::npos) {
      const auto args = line.substr(split + 1);
      const char *end = args.data() + args.size();
      const auto first = std::from_chars(args.data(), end, duty);
      bool valid = first.ec == std::errc{} && first.ptr != end && *first.ptr == ' ';
      if (valid) {
        const auto last = std::from_chars(first.ptr + 1, end, duration);
        valid = last.ec == std::errc{} && last.ptr == end;
      }
      if (!valid || (duty != 40 && duty != 75 && duty != 100) || duration <= 0) {
        ESP_LOGI("TeoMotor", "Serial: %.*s [40/75/100 duration_ms]", int(name.size()), name.data());
        return true;
      }
    }
    std::lock_guard<std::mutex> lock(mu);
    const char *block = nullptr;
#ifndef TEO_HOST_TEST
    block = TeoFull::MotionBlock();
#endif
    if (auto_enabled || !ready || block || engine.Moving() || engine.fault || engine.emergency ||
        engine.inhibited || !engine.Start({action, duration, duty}, Now(), true)) {
      ESP_LOGI("TeoMotor", "Serial motion rejected: %s", block ? block : "motor unavailable");
      return true;
    }
    engine.Invalidate();
    last_reject = "";
    motion_started = Now();
    ESP_LOGI("TeoMotor", "Serial %.*s duty=%d%% duration=%lld ms at 500Hz",
             int(name.size()), name.data(), duty, static_cast<long long>(duration));
    return true;
  }
  return false;
}
void Listen(bool on) {
  std::lock_guard<std::mutex> lock(mu);
  engine.Listen(on, Now());
}
void Vad(bool speaking) {
  static bool active = false;
  std::lock_guard<std::mutex> lock(mu);
  if (speaking) {
    if (!active) {
      stt_result_ticket=0;
      engine.Vad(Now());
    }
    else
      engine.RefreshVad(Now());
  }
  active = speaking;
}
void Stt(const std::string &text) {
#ifndef TEO_HOST_TEST
  const auto normalized=teo::Normalize(text);
  if(normalized=="dừng để trò chuyện" || normalized=="dừng để nói chuyện" ||
     normalized=="tạm dừng tự hành" || normalized=="tắt tự hành" || normalized=="tat tu hanh" || normalized=="tam dung tu hanh" || normalized=="dung de tro chuyen") {
    Stop();
    return;
  }
#endif
  [[maybe_unused]] bool fresh = false;
  [[maybe_unused]] bool service_turn = false;
  [[maybe_unused]] bool report_reject = false;
  {
    std::lock_guard<std::mutex> lock(mu);
    auto now = Now();
    fresh = engine.Fresh(now);
    if(fresh) stt_result_ticket=0;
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
    const bool allowed = stopping || action == teo::Action::Status ||
        (!auto_enabled && ready && !block && !engine.emergency && !engine.fault && !engine.inhibited);
    if (stopping) { auto_enabled = false; web_motion=false; }
    if (stopping)
      stop_reason = action == teo::Action::Emergency ? "dung_khan_cap_giong_noi" : "voice stop";
    const bool was_moving = engine.Moving();
    const bool executed = stopping || (parsed && engine.grant &&
        engine.Execute(engine.generation, now, allowed));
    if (!parsed && fresh)
      last_reject = "cau_lenh_chua_ho_tro";
    if (parsed && !executed)
      last_reject = !ready || engine.fault ? "loi_driver_PWM" :
                    engine.emergency ? "dung_khan_cap_giong_noi" :
                    engine.inhibited ? "dang_bao_tri_hoac_kiem_thu" :
                    block ? block :
                    "lenh_bi_tu_choi";
    if (executed && web_motion && (action==teo::Action::Speed || action==teo::Action::Faster || action==teo::Action::Slower)) engine.Targets();
    if (executed && !was_moving && engine.Moving()) {
      motion_started = now;
      ESP_LOGI("TeoMotor", "Voice target=%d/%d duty%%, %d Hz, duration=%lld ms",
               engine.target_left, engine.target_right, pwm_hz,
               static_cast<long long>(engine.deadline == INT64_MAX ? -1 : engine.deadline - engine.dead_until));
    }
    if (executed) last_reject = "";
    if (parsed) { stt_result_ticket=engine.generation; stt_result_ok=executed; stt_result_until=now+5000; }
    if (action == teo::Action::Unlock || action == teo::Action::Lock || action == teo::Action::Emergency)
      ESP_LOGI("TeoMotor", "Lock action=%d accepted=%d emergency=%d reason=%s",
               int(action), executed, engine.emergency, last_reject);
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
McpScope::McpScope(uint64_t ticket) { mcp_ticket=ticket; }
McpScope::~McpScope() { mcp_ticket=0; }
uint64_t Ticket() {
  std::lock_guard<std::mutex> lock(mu);
  if(!engine.grant && stt_result_ticket && Now()<=stt_result_until)return stt_result_ticket;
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
void EmergencyStop() {
  std::lock_guard<std::mutex> lock(mu);
  engine.emergency=true; auto_enabled=false; web_motion=false;
  engine.Stop(Now()); if(ready) Write();
}
bool WebPress(int direction) {
  std::lock_guard<std::mutex> lock(mu);
  if(direction<0||direction>3||!ready||engine.fault||engine.emergency||engine.inhibited||auto_enabled||engine.Moving()) return false;
#ifndef TEO_HOST_TEST
  if(!TeoFull::MotionAllowed()) return false;
#endif
  const teo::Action dirs[]={teo::Action::Forward,teo::Action::Backward,teo::Action::Left,teo::Action::Right};
  engine.Invalidate(); const auto now=Now();
  if(!engine.Start({dirs[direction],450,0},now,true)) return false;
  web_until=now+450; web_motion=true; motion_started=now; last_reject=""; return true;
}
bool WebRenew() {
  std::lock_guard<std::mutex> lock(mu); const auto now=Now();
  if(!web_motion||!engine.Moving()||now>=web_until||engine.fault||engine.emergency||engine.inhibited) return false;
#ifndef TEO_HOST_TEST
  if(!TeoFull::MotionAllowed()) return false;
#endif
  web_until=now+450; engine.deadline=web_until; return true;
}
void WebRelease() {
  std::lock_guard<std::mutex> lock(mu);
  if(!web_motion) return;
  web_motion=false; engine.Stop(Now()); if(ready) Write();
}
bool SetSpeed(int percent) {
  std::lock_guard<std::mutex> lock(mu);
  if(percent<1||percent>100||engine.fault||engine.emergency||engine.inhibited) return false;
  engine.speed=percent;
  if(engine.Moving()&&!auto_enabled&&(!engine.diagnostic||web_motion)) engine.Targets();
  return true;
}
int SelectedSpeed() { std::lock_guard<std::mutex> lock(mu); return engine.speed; }
bool SafetyLocked() { std::lock_guard<std::mutex> lock(mu); return !ready||engine.fault||engine.emergency||engine.inhibited; }
void RegisterTools() {
  auto &m = McpServer::GetInstance();
  m.AddTool("self.motor.execute",
            "Chỉ gọi khi người dùng trực tiếp yêu cầu motor, không gọi từ câu hỏi, phủ định, "
            "trích dẫn, tiếng nền hoặc câu trả lời của AI. Chuyển cách nói tự nhiên thành plan: "
            "move forward, move backward, turn left, turn right, speed up, slow down, "
            "speed 1/2/3. Ví dụ 'move forward 3 seconds @75;turn left 1 second'. "
            "Mỗi bước trước bước cuối cần thời gian. Muốn kết thúc bằng dừng thì đặt thời "
            "gian cho cả bước cuối, không gửi stop ngay. Không phát lại lệnh cũ. "
            "Dừng ngay dùng self.motor.stop. Không suy diễn góc quay, không encoder. "
            "Chỉ báo PWM đã xuất nếu trạng thái cho thấy PWM khác 0.",
            PropertyList({Property("plan", kPropertyTypeString)}),
            [](const PropertyList &p) -> ReturnValue {
              const auto text = p["plan"].value<std::string>();
              auto plan = teo::ParsePlan(text);
              std::lock_guard<std::mutex> lock(mu);
              const auto now = Now();
              if (mcp_ticket && mcp_ticket == stt_result_ticket && now <= stt_result_until)
                return std::string(stt_result_ok ? "STT đã chấp nhận lệnh; không chạy lại. " : "STT từ chối lệnh; không chạy lại. ") + StatusLocked();
              if (mcp_ticket != engine.generation)
                return std::string("Lượt lệnh motor đã hết hiệu lực; không chạy lại.");
              if (!engine.mcp_intent || !engine.grant)
                return std::string("Không có quyền chạy từ STT. ") + StatusLocked();
              const char *block = nullptr;
#ifndef TEO_HOST_TEST
              block = TeoFull::MotionBlock();
#endif
              const bool safe = !auto_enabled && ready && !block && !engine.emergency && !engine.fault && !engine.inhibited;
              if (!engine.ExecutePlan(plan, engine.generation, now, safe))
                return std::string("Lệnh motor bị từ chối: ") +
                       (block ? block : "plan không hợp lệ, đã hết hạn hoặc motor chưa sẵn sàng");
              stt_result_ticket=mcp_ticket;stt_result_ok=true;stt_result_until=now+5000;
              last_reject = "";
              if (!motion_started && engine.Moving()) motion_started = now;
              return std::string("Firmware đã chấp nhận lệnh. ") + StatusLocked();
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
