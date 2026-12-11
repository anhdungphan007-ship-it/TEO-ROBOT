#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>

namespace teo {
enum class Action {
  None,
  TestLeft,
  TestRight,
  Forward,
  Backward,
  Left,
  Right,
  Stop,
  Faster,
  Slower,
  Speed,
  Status,
  AutoEnable, AutoDisable, AutoGo, Arm, Disarm
};
struct Command {
  Action action = Action::None;
  int ms = 200;
  int speed = 25;
  int level = 0;
};
// Deliberately closed grammar: unknown, questions, negations and quotations
// fail closed. STT can punctuate an imperative with a full stop. Never strip
// question/quote marks.
inline std::string Normalize(std::string s) {
  for (auto &ch : s)
    if (ch >= 'A' && ch <= 'Z')
      ch = static_cast<char>(ch + 32);
  const std::pair<const char *, const char *> upper[] = {
      {"T", "t"}, {"Đ", "đ"}, {"L", "l"}, {"Q", "q"}, {"D", "d"}, {"H", "h"},
      {"C", "c"}, {"B", "b"}, {"V", "v"}, {"N", "n"}, {"K", "k"}};
  for (auto p : upper) {
    size_t i = 0;
    while ((i = s.find(p.first, i)) != std::string::npos) {
      s.replace(i, std::string(p.first).size(), p.second);
      i += std::string(p.second).size();
    }
  }
  while (!s.empty() && (s.back() == ' ' || s.back() == '.' || s.back() == '!'))
    s.pop_back();
  while (!s.empty() && s.front() == ' ')
    s.erase(0, 1);
  for (auto p : {"tèo ơi, ", "tèo ơi ", "tèo, ", "tèo ", "hãy ", "cho robot ", "cho motor "})
    if (s.rfind(p, 0) == 0) {
      s.erase(0, std::string(p).size());
      break;
    }
  for (auto p : {" giúp tao", " giúp tôi", " nhé", " đi"}) {
    std::string t = p;
    if (s.size() > t.size() &&
        s.compare(s.size() - t.size(), t.size(), t) == 0) {
      s.resize(s.size() - t.size());
      break;
    }
  }
  return s;
}
inline Command Parse(std::string s) {
  s = Normalize(s);
  // Whole-command allowlist for unaccented transcripts. Preserve question marks.
  const std::pair<const char*, const char*> aliases[] = {
      {"tien", "tiến"}, {"tien len", "tiến lên"}, {"tien 2 giay", "tiến 2 giây"},
      {"tien 2 giây", "tiến 2 giây"}, {"tiến 2 giay", "tiến 2 giây"},
      {"lui", "lùi"}, {"lui lai", "lùi lại"}, {"lui 2 giay", "lùi 2 giây"},
      {"lui 2 giây", "lùi 2 giây"}, {"lùi 2 giay", "lùi 2 giây"},
      {"quay trai", "quay trái"}, {"quay phai", "quay phải"},
      {"tang toc", "tăng tốc"}, {"giam toc", "giảm tốc"},
      {"dung ngay", "dừng ngay"}, {"thu motor trai", "thử motor trái"},
      {"thu motor phai", "thử motor phải"},
  };
  for (const auto &alias : aliases)
    if (s == alias.first) {
      s = alias.second;
      break;
    }
  if (s == "bật chế độ tự động né vật cản" || s == "bat che do tu dong ne vat can")
    return {Action::AutoEnable};
  if (s == "tắt chế độ tự động né vật cản" || s == "tat che do tu dong ne vat can")
    return {Action::AutoDisable};
  if (s == "tự động di chuyển" || s == "tu dong di chuyen")
    return {Action::AutoGo, -1};
  if (s == "mở khóa motor" || s == "mo khoa motor")
    return {Action::Arm};
  if (s == "khóa motor" || s == "khoa motor")
    return {Action::Disarm};
  Command c;
  for (int level = 1; level <= 3; ++level) {
    const auto number = std::to_string(level);
    for (const auto prefix : {"tốc độ ", "toc do "}) {
      const auto phrase = std::string(prefix) + number;
      if (s == phrase)
        return {Action::Speed, 200, 0, level};
      const auto suffix = " " + phrase;
      if (s.size() > suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0) {
        s.resize(s.size() - suffix.size());
        c.level = level;
      }
    }
  }
  const std::pair<const char*, int> durations[] = {
      {" 10 giây", 10000}, {" 10 giay", 10000}, {" 5 giây", 5000},
      {" 5 giay", 5000}, {" năm giây", 5000}, {" hai giây", 2000},
      {" 2 giây", 2000}, {" một giây", 1000}, {" 1 giây", 1000},
      {" ba giây", 3000}, {" 3 giây", 3000},
  };
  for (const auto &duration : durations) {
    const std::string suffix = duration.first;
    if (s.size() > suffix.size() &&
        s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0) {
      c.ms = duration.second;
      s.resize(s.size() - suffix.size());
      break;
    }
  }
  if (s == "tien" || s == "tien len") s = "tiến";
  if (s == "lui" || s == "lui lai") s = "lùi";
  if (s == "tiến liên tục" || s == "tien lien tuc")
    return {Action::Forward, -1};
  if (s == "lùi liên tục" || s == "lui lien tuc")
    return {Action::Backward, -1};
  if (s == "quay trái liên tục" || s == "quay trai lien tuc")
    return {Action::Left, -1};
  if (s == "quay phải liên tục" || s == "quay phai lien tuc")
    return {Action::Right, -1};
  if (s == "tăng tốc 10%" || s == "tang toc 10%")
    return {Action::Faster, 200, 10};
  if (s == "giảm tốc 10%" || s == "giam toc 10%")
    return {Action::Slower, 200, 10};
  if (s == "thử motor trái" || s == "kiểm tra motor trái")
    c.action = Action::TestLeft;
  else if (s == "thử motor phải" || s == "kiểm tra motor phải")
    c.action = Action::TestRight;
  else if (s == "nhích tới" || s == "nhích lên" || s == "nhích tới một chút" ||
           s == "tiến" || s == "tiến lên" || s == "đi tới" || s == "đi thẳng" ||
           s == "move forward" || s == "go forward")
    c.action = Action::Forward;
  else if (s == "lùi một chút" || s == "lùi lại một chút" || s == "lùi" ||
           s == "lùi lại" || s == "đi lùi" || s == "move backward" ||
           s == "go backward")
    c.action = Action::Backward;
  else if (s == "quay sang trái" || s == "quay trái" || s == "rẽ trái" ||
           s == "turn left")
    c.action = Action::Left;
  else if (s == "quay sang phải" || s == "quay phải" || s == "rẽ phải" ||
           s == "turn right")
    c.action = Action::Right;
  else if (s == "dừng" || s == "dừng ngay" || s == "dừng lại" || s == "stop" ||
           s == "stop now" || s == "dừng khẩn cấp" || s == "dung khan cap")
    c.action = Action::Stop;
  else if (s == "đi nhanh hơn" || s == "nhanh hơn" || s == "tăng tốc" ||
           s == "speed up" || s == "chạy nhanh hơn" || s == "chay nhanh hon")
    c.action = Action::Faster;
  else if (s == "đi chậm hơn" || s == "chậm hơn" || s == "giảm tốc" ||
           s == "chạy chậm" || s == "slow down" || s == "chạy chậm hơn" || s == "chay cham hon")
    c.action = Action::Slower;
  else if (s == "kiểm tra trạng thái motor" || s == "trạng thái motor" || s == "kiểm tra tốc độ hiện tại" || s == "kiem tra toc do hien tai")
    c.action = Action::Status;
  else
    for (int n = 0; n <= 100; n++)
      if (s == "đặt tốc độ " + std::to_string(n) + " phần trăm" ||
          s == "tốc độ " + std::to_string(n) + "%" ||
          s == "đặt tốc độ " + std::to_string(n) + "%" ||
          s == "chạy ở tốc độ " + std::to_string(n) + "%" ||
          s == "chay o toc do " + std::to_string(n) + "%") {
        c.action = Action::Speed;
        c.speed = n;
        break;
      }
  if (c.level && c.action != Action::Forward && c.action != Action::Backward) return {};
  return c;
}
struct Engine {
  bool inhibited = false, online = false, listening = false, fault = false,
       grant = false, vad = false, seen = false;
  int speed = 40, left = 0, right = 0, target_left = 0, target_right = 0;
  int trim_left = 100, trim_right = 100;
  bool invert_left = false, invert_right = false;
  int last_left = 0, last_right = 0;
  int64_t deadline = 0, quiet_until = 0, vad_at = 0, grant_until = 0,
          dead_until = 0, stopped_at = 0, turn_end = 0;
  uint64_t generation = 1;
  Command command;
  Action active_action = Action::None;
  static int Sign(int n) { return (n > 0) - (n < 0); }
  bool diagnostic = false, auto_enabled = false, auto_suspended = false;
  uint64_t stop_epoch = 0;
  int direction_left = 0, direction_right = 0;
  static int DutyForLevel(int level) { return level == 1 ? 40 : level == 2 ? 75 : 100; }
  void RefreshTargets() {
    const int duty = (active_action == Action::TestLeft || active_action == Action::TestRight)
                         ? std::min(speed, 20) : speed;
    target_left = direction_left * duty * trim_left / 100;
    target_right = direction_right * duty * trim_right / 100;
  }
  bool voice_armed = false;
  bool Moving() const { return deadline != 0; }
  void Invalidate() {
    turn_end = 0;
    grant = false;
    vad = false;
    seen = false;
    ++generation;
  }
  void Stop(int64_t now) {
    ++stop_epoch;
    auto_suspended = false;
    if (left)
      last_left = Sign(left);
    if (right)
      last_right = Sign(right);
    if (Moving() || left || right)
      stopped_at = now;
    left = right = target_left = target_right = 0;
    deadline = 0;
    diagnostic = false;
    active_action = Action::None;
    Invalidate();
  }
  void Session(bool open, int64_t now) {
    Stop(now);
    voice_armed = false;
    online = open;
    listening = false;
  }
  void Listen(bool on, int64_t now) {
    if (on == listening)
      return;
    listening = on;
    if (on) {
      vad = false;
      seen = false;
      turn_end = 0;
      quiet_until = std::max(quiet_until, now + 1500);
    } else { // A server TTS header may arrive before STT; actual DAC output
             // still invalidates the turn.
      grant = false;
      ++generation;
      turn_end = now + 1000;
    }
  }
  const char *RejectReason(int64_t now) const {
    if (!online)
      return "mat_phien_AI";
    if (now < quiet_until)
      return "cho_het_tieng_loa";
    if (!listening && (!turn_end || now > turn_end))
      return "khong_trong_luot_nghe";
    if (!vad)
      return "thieu_VAD_giong_noi";
    if (seen)
      return "luot_da_xu_ly";
    if (now < vad_at || now - vad_at > 10000)
      return "luot_giong_noi_qua_han";
    return "";
  }
  bool Fresh(int64_t now) const { return RejectReason(now)[0] == 0; }
  void Speaker(int64_t now) {
    quiet_until = now + 1500;
    Invalidate();
  }
  void Vad(int64_t now) {
    if (online && listening && now >= quiet_until) {
      vad = true;
      seen = false;
      vad_at = now;
      InvalidateGrant();
    }
  }
  void RefreshVad(int64_t now) {
    if (online && listening && !seen && now >= quiet_until) {
      vad = true;
      vad_at = now;
    }
  }
  void InvalidateGrant() {
    grant = false;
    ++generation;
  }
  bool Stt(const std::string &text, int64_t now) {
    if (!Fresh(now))
      return false;
    seen = true;
    InvalidateGrant();
    command = Parse(text);
    if (command.action == Action::Stop) {
      voice_armed = false;
      Stop(now);
      return true;
    }
    if (command.action == Action::None)
      return false;
    grant = true;
    grant_until = now + 5000;
    return true;
  }
  bool Execute(uint64_t ticket, int64_t now) {
    if (ticket != generation || !grant || !online || fault || inhibited ||
        now > grant_until)
      return false;
    grant = false;
    ++generation;
    auto c = command;
    if (c.action == Action::Faster || c.action == Action::Slower ||
        c.action == Action::Speed) {
      if (c.action == Action::Speed)
        speed = c.level ? DutyForLevel(c.level) : std::clamp(c.speed, 0, 100);
      else if (c.action == Action::Faster)
        speed = speed < 40 ? 40 : speed < 75 ? 75 : 100;
      else
        speed = speed > 75 ? 75 : 40;
      if (Moving() && !diagnostic && !auto_suspended)
        RefreshTargets();
      return true;
    }
    if (c.action == Action::AutoDisable) {
      auto_enabled = false;
      Stop(now);
      return true;
    }
    if (c.action == Action::AutoEnable) {
      if (Moving()) return false;
      auto_enabled = true;
      return true;
    }
    if (c.action == Action::AutoGo && !auto_enabled) return false;
    if (c.action == Action::Status)
      return true;
    if (Moving())
      return false; // No queue, replacement or duration accumulation.
    int l = 0, r = 0;
    switch (c.action) {
    case Action::TestLeft:
      l = 1;
      r = 0;
      c.ms = 200;
      break;
    case Action::TestRight:
      l = 0;
      r = 1;
      c.ms = 200;
      break;
    case Action::AutoGo:
    case Action::Forward:
      l = r = 1;
      break;
    case Action::Backward:
      l = r = -1;
      break;
    case Action::Left:
      l = -1;
      r = 1;
      break;
    case Action::Right:
      l = 1;
      r = -1;
      break;
    default:
      return false;
    }
    l *= invert_left ? -1 : 1;
    r *= invert_right ? -1 : 1;
    bool reverse =
        (last_left && l != last_left) || (last_right && r != last_right);
    dead_until = reverse ? std::max(now, stopped_at + 150) : now;
    if (c.level)
      speed = DutyForLevel(c.level);
    direction_left = l;
    direction_right = r;
    active_action = c.action == Action::AutoGo ? Action::Forward : c.action;
    RefreshTargets();
    deadline = c.ms == -1 ? INT64_MAX : now + c.ms;
    return true;
  }
  bool StartDiagnostic(bool left_motor, int duty, int64_t now) {
    return StartDiagnostic(left_motor, !left_motor, false, duty, now);
  }
  bool StartDiagnostic(bool left_motor, bool right_motor, bool reverse,
                       int duty, int64_t now, int duration_ms = 500) {
    if (Moving() || inhibited || fault ||
        (!left_motor && !right_motor) || duty < 1 || duty > 100 || duration_ms < 1 || duration_ms > (duty > 40 ? 5000 : 10000))
      return false;
    Invalidate();
    diagnostic = true;
    const int signed_duty = reverse ? -duty : duty;
    target_left = left_motor ? signed_duty : 0;
    target_right = right_motor ? signed_duty : 0;
    dead_until = std::max(now, stopped_at + 150);
    deadline = dead_until + duration_ms;
    active_action = left_motor ? Action::TestLeft : Action::TestRight;
    return true;
  }
  void Tick(int64_t now) {
    if (inhibited || (!online && !diagnostic) || fault || (deadline && now >= deadline)) {
      Stop(now);
      return;
    }
    if (!deadline || now < dead_until)
      return;
    auto ramp = [](int value, int target) {
      return value < target ? std::min(value + 2, target)
                            : std::max(value - 2, target);
    };
    left = ramp(left, target_left);
    right = ramp(right, target_right);
  }
};
} // namespace teo
