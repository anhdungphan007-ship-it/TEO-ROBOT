#pragma once
#include <algorithm>
#include <array>
#include <string_view>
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
  Status, Unlock, Lock, Emergency
};
struct Command {
  Action action = Action::None;
  int64_t ms = -1;
  int speed = 0;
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
  for (auto p : { "tèo ơi, ", "tèo ơi ", "tèo, ", "tèo ", "teo oi, ", "teo oi ", "teo, ", "teo ", "hãy ", "hay ", "cho robot ", "cho motor "})
    if (s.rfind(p, 0) == 0) {
      s.erase(0, std::string(p).size());
      break;
    }
  for (auto p : {" giúp tao", " giúp tôi", " nhé", " đi", " giup tao", " giup toi", " nhe", " di"}) {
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
  Command c;
  bool has_time = false;
  const std::pair<const char*, int> words[] = {
      {" một giây", 1000}, {" hai giây", 2000}, {" ba giây", 3000},
      {" bốn giây", 4000}, {" năm giây", 5000}, {" mười giây", 10000},
  };
  for (const auto &word : words) {
    const std::string suffix = word.first;
    if (s.size() > suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0) {
      c.ms = word.second;
      s.resize(s.size() - suffix.size());
      has_time = true;
      break;
    }
  }
  for (const std::string suffix : {" giây", " giay", " second", " seconds"}) {
    if (has_time || s.size() <= suffix.size() ||
        s.compare(s.size() - suffix.size(), suffix.size(), suffix) != 0)
      continue;
    const auto end = s.size() - suffix.size();
    const auto begin = s.rfind(' ', end - 1);
    if (begin == std::string::npos || begin + 1 == end)
      return {};
    int64_t seconds = 0;
    for (auto i = begin + 1; i < end; ++i) {
      if (s[i] < '0' || s[i] > '9' || seconds > (INT64_MAX / 1000 - (s[i] - '0')) / 10)
        return {};
      seconds = seconds * 10 + (s[i] - '0');
    }
    if (!seconds) return {};
    c.ms = seconds * 1000;
    s.resize(begin);
    if (s.size() > 4 && s.compare(s.size() - 4, 4, " for") == 0)
      s.resize(s.size() - 4);
    has_time = true;
  }
  bool continuous = false;
  for (const std::string suffix : {" liên tục", " lien tuc", " continuously"}) {
    if (s.size() > suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0) {
      if (has_time) return {};
      continuous = true;
      s.resize(s.size() - suffix.size());
      break;
    }
  }
  if (s == "tien" || s == "tien len" || s == "di toi" || s == "di thang" || s == "chạy tới" || s == "chay toi") s = "tiến";
  if (s == "lui" || s == "lui lai" || s == "di lui") s = "lùi";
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
           s == "turn left" || s == "quay trai" || s == "re trai" || s == "quay sang trai")
    c.action = Action::Left;
  else if (s == "quay sang phải" || s == "quay phải" || s == "rẽ phải" ||
           s == "turn right" || s == "quay phai" || s == "re phai" || s == "quay sang phai")
    c.action = Action::Right;
  else if (s == "dừng" || s == "dừng ngay" || s == "dừng lại" || s == "stop" ||
           s == "đứng im" || s == "thôi không chạy nữa" || s == "stop now" || s == "dung" || s == "dung lai")
    c.action = Action::Stop;
  else if (s == "dừng khẩn cấp" || s == "dung khan cap" || s == "emergency stop")
    c.action = Action::Emergency;
  else if (s == "mở khóa motor" || s == "mở khóa động cơ" || s == "unlock motor" ||
           s == "mo khoa motor" || s == "mo khoa dong co")
    c.action = Action::Unlock;
  else if (s == "khóa motor" || s == "khóa động cơ" || s == "lock motor" ||
           s == "khoa motor" || s == "khoa dong co")
    c.action = Action::Lock;
  else if (s == "đi nhanh hơn" || s == "nhanh hơn" || s == "tăng tốc" || s == "tang toc" || s == "tăng tốc độ" || s == "tang toc do" ||
           s == "speed up" || s == "chạy nhanh hơn" || s == "chay nhanh hon")
    c.action = Action::Faster;
  else if (s == "đi chậm hơn" || s == "chậm hơn" || s == "giảm tốc" || s == "giam toc" || s == "giảm tốc độ" || s == "giam toc do" ||
           s == "chậm lại" || s == "cham lai" || s == "chạy chậm" || s == "slow down" || s == "chạy chậm hơn" || s == "chay cham hon")
    c.action = Action::Slower;
  else if (s == "kiểm tra trạng thái motor" || s == "trạng thái motor")
    c.action = Action::Status;
  else if (s == "tốc độ 1" || s == "toc do 1" || s == "speed 1")
    c = {Action::Speed, -1, 40};
  else if (s == "tốc độ 2" || s == "toc do 2" || s == "speed 2")
    c = {Action::Speed, -1, 75};
  else if (s == "tốc độ 3" || s == "toc do 3" || s == "speed 3")
    c = {Action::Speed, -1, 100};
  else
    for (int n = 1; n <= 100; n++)
      if (s == "đặt tốc độ " + std::to_string(n) + " phần trăm" ||
          s == "dat toc do " + std::to_string(n) + " phan tram" ||
          s == "toc do " + std::to_string(n) + "%" ||
          s == "tốc độ " + std::to_string(n) + "%" ||
          s == "đặt tốc độ " + std::to_string(n) + "%" ||
          s == "chạy ở tốc độ " + std::to_string(n) + "%" ||
          s == "chay o toc do " + std::to_string(n) + "%") {
        c.action = Action::Speed;
        c.speed = n;
        break;
      }
  if ((has_time || continuous) && c.action != Action::Forward && c.action != Action::Backward &&
      c.action != Action::Left && c.action != Action::Right)
    return {};
  if (!has_time && !continuous && (c.action == Action::Forward || c.action == Action::Backward || c.action == Action::Left || c.action == Action::Right))
    c.ms = (c.action == Action::Left || c.action == Action::Right) ? 1000 : 2000;
  if (!has_time && !continuous && (s.find("một chút") != std::string::npos || s.rfind("nhích", 0) == 0))
    c.ms = 200;
  return c;
}
inline bool IsDrive(Action action) {
  return action == Action::Forward || action == Action::Backward ||
         action == Action::Left || action == Action::Right;
}
inline bool MotorIntent(const std::string &text) {
  const auto s = Normalize(text);
  for (const auto word : {"?", "\"", "'", "không ", "khong ", " không", " khong", "đừng ", "dung co ",
                          "ví dụ", "giả sử", "nếu ", "don't ", "do not ", "how "})
    if (s.find(word) != std::string::npos)
      return false;
  for (std::string_view start : {"tiến", "tien", "lùi", "lui", "xoay", "quay", "chạy", "chay",
                                 "nhích", "đi tới", "de xe", "rẽ", "tăng tốc", "giảm tốc",
                                 "tiếp tục chạy", "làm lại như vừa rồi", "move", "turn"})
    if (s == start || (s.compare(0, start.size(), start) == 0 &&
                      s.size() > start.size() && s[start.size()] == ' '))
      return true;
  return false;
}
struct Plan {
  std::array<Command, 4> steps{};
  size_t count = 0;
};
inline Plan ParsePlan(const std::string &text) {
  if (text.size() > 160) return {};
  Plan plan;
  size_t start = 0;
  for (;;) {
    const auto end = text.find(';', start);
    auto step = text.substr(start, end - start);
    // Optional explicit speed for each drive step.
    const auto speed_at = step.find(" @");
    int speed = 0;
    if (speed_at != std::string::npos) {
      const auto speed_text = step.substr(speed_at + 2);
      speed = speed_text == "40" ? 40 : speed_text == "75" ? 75 : speed_text == "100" ? 100 : 0;
      if (!speed) return {};
      step.resize(speed_at);
    }
    auto c = Parse(step);
    if (IsDrive(c.action)) c.speed = speed;
    else if (speed || plan.count || end != std::string::npos ||
             (c.action != Action::Faster && c.action != Action::Slower &&
              c.action != Action::Speed && c.action != Action::Status))
      return {};
    if (plan.count == plan.steps.size() || (end != std::string::npos && c.ms <= 0))
      return {};
    plan.steps[plan.count++] = c;
    if (end == std::string::npos) return plan;
    start = end + 1;
  }
}
struct Engine {
  bool inhibited = false, online = false, listening = false, fault = false,
       grant = false, vad = false, seen = false;
  bool emergency = false;
  int direction_left = 0, direction_right = 0;
  int speed = 40, left = 0, right = 0, target_left = 0, target_right = 0;
  int trim_left = 100, trim_right = 100;
  bool invert_left = false, invert_right = false;
  int last_left = 0, last_right = 0;
  int64_t deadline = 0, quiet_until = 0, vad_at = 0, grant_until = 0,
          dead_until = 0, stopped_at = 0, turn_end = 0;
  uint64_t generation = 1;
  Command command;
  Command previous_drive;
  Plan queued;
  size_t next_step = 0;
  bool mcp_intent = false, mcp_continuous = false;
  Action active_action = Action::None;
  static int Sign(int n) { return (n > 0) - (n < 0); }
  bool diagnostic = false;
  bool Moving() const { return deadline != 0; }
  void Invalidate() {
    turn_end = 0;
    grant = false;
    mcp_intent = false;
    vad = false;
    seen = false;
    ++generation;
  }
  void Stop(int64_t now) {
    if (left)
      last_left = Sign(left);
    if (right)
      last_right = Sign(right);
    if (Moving() || left || right)
      stopped_at = now;
    left = right = target_left = target_right = 0;
    deadline = 0;
    queued = {};
    next_step = 0;
    diagnostic = false;
    active_action = Action::None;
    Invalidate();
  }
  void Session(bool open, int64_t now) {
    Stop(now);
    previous_drive = {};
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
      if (!mcp_intent) InvalidateGrant();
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
    mcp_intent = false;
    ++generation;
  }
  bool Stt(const std::string &text, int64_t now) {
    auto parsed = Parse(text);
    if (parsed.action == Action::Emergency || parsed.action == Action::Stop ||
        parsed.action == Action::Lock) {
      if (parsed.action == Action::Emergency) emergency = true;
      Stop(now);
      command = parsed;
      return true;
    }
    if (!Fresh(now))
      return false;
    seen = true;
    InvalidateGrant();
    command = parsed;
    mcp_intent = parsed.action == Action::None && MotorIntent(text);
    const auto normalized=Normalize(text);
    mcp_continuous=normalized.find("liên tục")!=std::string::npos||normalized.find("lien tuc")!=std::string::npos||normalized.find("continuously")!=std::string::npos;
    grant = parsed.action != Action::None || mcp_intent;
    grant_until = now + 5000;
    return command.action != Action::None;
  }
  void Targets() {
    const int duty = active_action == Action::TestLeft || active_action == Action::TestRight
                         ? std::min(speed, 20) : speed;
    target_left = direction_left * duty * trim_left / 100;
    target_right = direction_right * duty * trim_right / 100;
  }
  bool Execute(uint64_t ticket, int64_t now, bool safe = true) {
    if (ticket != generation || !grant || !online || now > grant_until)
      return false;
    InvalidateGrant();
    auto c = command;
    if (c.action == Action::Status)
      return true;
    if (fault || inhibited || emergency || !safe)
      return false;
    if (c.action == Action::Unlock) return true; // Compatibility: no ordinary lock.
    if (c.action == Action::Faster || c.action == Action::Slower || c.action == Action::Speed) {
      speed = c.action == Action::Speed ? c.speed :
          c.action == Action::Faster ? (speed < 40 ? 40 : speed < 75 ? 75 : 100) :
                                       (speed > 75 ? 75 : 40);
      if (Moving() && !diagnostic) Targets();
      return true;
    }
    if (Moving())
      return false; // No queue, replacement or duration accumulation.
    return Start(c, now);
  }
  bool Start(Command c, int64_t now, bool serial = false) {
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
    if (c.ms >= 0 && c.ms >= INT64_MAX - dead_until)
      return false;
    diagnostic = serial;
    direction_left = l;
    direction_right = r;
    active_action = c.action;
    Targets();
    if (c.speed) {
      target_left = direction_left * c.speed * trim_left / 100;
      target_right = direction_right * c.speed * trim_right / 100;
    }
    deadline = c.ms == -1 ? INT64_MAX : dead_until + c.ms;
    if (!serial && IsDrive(c.action)) previous_drive = c;
    return true;
  }
  bool StartDiagnostic(bool left_motor, int duty, int64_t now) {
    return StartDiagnostic(left_motor, !left_motor, false, duty, now);
  }
  bool StartDiagnostic(bool left_motor, bool right_motor, bool reverse,
                       int duty, int64_t now, int duration_ms = 500) {
    if (Moving() || inhibited || fault || emergency ||
        (!left_motor && !right_motor) || duty < 1 || duty > 40 || duration_ms < 1 || duration_ms > 10000)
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
  bool ExecutePlan(Plan plan, uint64_t ticket, int64_t now, bool safe) {
    if (!mcp_intent || !grant || ticket != generation || now > grant_until || !online)
      return false;
    if (!plan.count) { InvalidateGrant(); return false; }
    for(size_t i=0;i<plan.count;i++) if(plan.steps[i].ms<0 && !mcp_continuous){InvalidateGrant();return false;}
    command = plan.steps[0];
    if (!Execute(ticket, now, safe)) return false;
    if (plan.count > 1) {
      queued = plan;
      next_step = 1;
    }
    return true;
  }
  void Tick(int64_t now) {
    if (!Moving()) return;
    if (inhibited || (!online && !diagnostic) || fault || emergency) {
      Stop(now);
      return;
    }
    if (now >= deadline) {
      const auto plan = queued;
      const auto next = next_step;
      Stop(now);
      if (next < plan.count && Start(plan.steps[next], now)) {
        queued = plan;
        next_step = next + 1;
      }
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
