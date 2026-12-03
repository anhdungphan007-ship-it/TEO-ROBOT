#include "vehicle.hpp"
#include <algorithm>
namespace teo {
void Axis::stop() {
  target = actual = 0;
  pulse_start=-1;
  zero_since = -1;
}
void Axis::tick(int64_t now) {
  int sign = target > 0 ? 1 : target < 0 ? -1 : 0;
  int desired = target;
  if (sign && last_sign && sign != last_sign) {
    desired = 0;
    if (actual == 0) {
      if (zero_since < 0)
        zero_since = now;
      if (now - zero_since >= 150) {
        last_sign = sign;
        pulse_start=-1;
        zero_since = -1;
        desired = target;
      }
    }
  } else if (sign) {
    last_sign = sign;
    zero_since = -1;
  }
  if(desired&&pulse_start<0)pulse_start=now;
  if(desired&&now-pulse_start<startup_ms&&std::abs(desired)<startup_pwm)desired=(desired>0?1:-1)*startup_pwm;
  if (actual < desired)
    actual = std::min(actual + ramp_step, desired);
  else if (actual > desired)
    actual = std::max(actual - ramp_step, desired);
}
bool Vehicle::configure(const VehicleConfig &c, std::string &error) {
  if(c.startup_pwm<0||c.startup_pwm>100||c.startup_ms<0||c.startup_ms>300||c.ramp_step<1||c.ramp_step>10){error="PWM khởi động 0–100%, xung0–300ms, ramp1–10%";return false;}
  if (c.rear_speed < 0 || c.rear_speed > (c.differential ? 100 : 50) || c.front_speed < 0 ||
      c.front_speed > (c.differential ? 100 : 50) || c.front_ms < 50 || c.front_ms > 500) {
    error = "Tốc độ 0–50%; xung trước 50–500 ms";
    return false;
  }
  for (int p : c.light_gpio)
    if (p != -1 && (c.differential || (p != 4 && p != 5))) {
      error = "GPIO đèn chỉ được đề xuất 4/5; cần kiểm tra xung đột";
      return false;
    }
  if (c.light_gpio[0] >= 0 && c.light_gpio[0] == c.light_gpio[1]) {
    error = "Hai nhóm đèn trùng GPIO";
    return false;
  }
  disarm("configuration_changed");
  config = c;
  for(auto*a:{&rear,&front}){a->startup_pwm=c.startup_pwm;a->startup_ms=c.startup_ms;a->ramp_step=c.ramp_step;}
  return true;
}
bool Vehicle::arm(bool wiring, bool wheels, bool pins_ok, std::string &error) {
  stop("arming");
  if (updating || estop || !wiring || !wheels || !pins_ok) {
    error = "Chưa đủ xác nhận dây/kê bánh, xung đột GPIO hoặc STOP đang khóa";
    return false;
  }
  armed = true;
  reason = "armed_stopped";
  return true;
}
void Vehicle::stop(const std::string &why) {
  rear.stop();
  front.stop();
  owner = ControlSource::None;
  session.clear();
  lease_until = rear_until = front_until = 0;
  reason = why;
}
void Vehicle::disarm(const std::string &why) {
  stop(why);
  armed = false;
  disable_lights();
}
void Vehicle::release(ControlSource source, const std::string &id,
                      uint32_t sequence) {
  std::string key = std::to_string(static_cast<int>(source)) + ":" + id;
  if (sequences.count(key) || sequences.size() < 16)
    sequences[key] = std::max(sequences[key], sequence);
  if (owner == source && session == id)
    stop("button_released");
}
void Vehicle::emergency() {
  estop = true;
  disarm("emergency_latched");
}
void Vehicle::clear_emergency() {
  disarm("emergency_reset_disarmed");
  estop = false;
}
void Vehicle::begin_update() {
  disarm("ota_locked");
  updating = true;
}
void Vehicle::finish_update() {
  updating = false;
  disarm("ota_finished_disarmed");
}
bool Vehicle::claim(ControlSource source, const std::string &id,
                    uint32_t sequence, int64_t now, std::string &error) {
  if (source == ControlSource::None || id.empty() || id.size() > 48) {
    error = "Phiên điều khiển không hợp lệ";
    return false;
  }
  if (!armed || estop || updating) {
    error = "Motor đang khóa";
    return false;
  }
  if (owner != ControlSource::None && (source != owner || session != id)) {
    if (source == ControlSource::Voice || owner == ControlSource::Phone) {
      error = "Phiên khác đang điều khiển; hãy STOP trước";
      return false;
    }
    stop("phone_preempts_voice");
  }
  std::string key = std::to_string(static_cast<int>(source)) + ":" + id;
  auto previous = sequences.find(key);
  if (previous != sequences.end() && sequence <= previous->second) {
    error = "Lệnh cũ/lặp bị từ chối";
    return false;
  }
  if (previous == sequences.end() && sequences.size() >= 16) {
    error = "Quá nhiều phiên; khởi động lại khi đã an toàn";
    return false;
  }
  sequences[key] = sequence;
  owner = source;
  session = id;
  lease_until = now + 450;
  return true;
}
bool Vehicle::heartbeat(ControlSource source, const std::string &id,
                        int64_t now) {
  if (owner != source || session != id || !moving())
    return false;
  lease_until = now + 450;
  return true;
}
bool Vehicle::drive(ControlSource source, const std::string &id,
                    uint32_t sequence, int rd, int fd, int duration,
                    int64_t now, std::string &error) {
  if (rd == 0 && fd == 0) {
    stop();
    return true;
  }
  if (rd < -1 || rd > 1 || fd < -1 || fd > 1 || duration < 1 ||
      duration > 3000) {
    error = "Hướng -1/0/1, thời lượng 1–3000 ms";
    return false;
  }
  if (rd && fd && !config.differential && !config.combined_calibrated) {
    error = "Chưa hiệu chuẩn phối hợp hai motor";
    return false;
  }
  if (!claim(source, id, sequence, now, error))
    return false;
  rear.target = rd * config.rear_speed;
  front.target = fd * config.front_speed;
  rear_until = rd ? now + duration : 0;
  front_until = fd ? now + (config.differential ? duration : std::min(duration, source == ControlSource::Voice ? std::min(config.front_ms, 200) : config.front_ms)) : 0;
  reason = "command_accepted_no_position_feedback";
  return true;
}
bool Vehicle::test_motor(ControlSource source, const std::string &id,
                         uint32_t sequence, int axis, int direction,
                         int percent, int duration, int64_t now,
                         std::string &error) {
  if (axis < 0 || axis > 1 || (direction != -1 && direction != 1) ||
      percent < (config.differential ? 0 : 10) || percent > (config.differential ? 100 : 50) || duration < 100 || duration > 400) {
    error = "Test: motor 0/1, chiều -1/1, PWM 10–50%, xung 100–400 ms";
    return false;
  }
  if (moving()) {
    error = "Dừng motor trước khi kiểm thử độc lập";
    return false;
  }
  // Keep arming, replay, ownership, front pulse and Wi-Fi/OTA interlocks.
  if (!drive(source, id, sequence, axis == 0 ? direction : 0,
             axis == 1 ? direction : 0, duration, now, error))
    return false;
  if (axis == 0) rear.target = direction * percent;
  else front.target = direction * percent;
  reason = axis == 0 ? "test_rear" : "test_front";
  return true;
}
bool Vehicle::adjust_speed(ControlSource source, const std::string &id,
                           uint32_t sequence, int delta, int64_t now,
                           std::string &error) {
  if (!armed || estop || updating) {
    error = "Motor đang khóa";
    return false;
  }
  if (moving()) {
    if (owner != source || session != id) {
      error = "Phiên khác đang điều khiển tốc độ";
      return false;
    }
    if (!claim(source, id, sequence, now, error))
      return false;
  }
  config.rear_speed = std::clamp(config.rear_speed + delta, 0, config.differential ? 100 : 50);
  if (rear.target)
    rear.target = (rear.target > 0 ? 1 : -1) * config.rear_speed;
  return true;
}
bool Vehicle::lights(bool enable, bool flash, int level, std::string &error,
                     int group) {
  if (group < 0 || group > 1 || config.light_gpio[group] < 0) {
    error = "Nhóm đèn chưa cấu hình";
    return false;
  }
  if (!light_armed || estop || updating) {
    error = "Đèn chưa được xác nhận an toàn";
    return false;
  }
  if (level < 0 || level > 100) {
    error = "Độ sáng 0–100%";
    return false;
  }
  manual_light[group] = enable;
  blink[group] = flash;
  brightness[group] = level;
  return true;
}
bool Vehicle::arm_lights(bool voltage, bool polarity, bool resistor,
                         bool pins_ok, std::string &error) {
  disable_lights();
  if (updating || estop || !voltage || !polarity || !resistor || !pins_ok ||
      config.light_gpio[0] < 0) {
    error = "Chưa xác nhận điện áp/cực tính/hạn dòng/GPIO đèn";
    return false;
  }
  light_armed = true;
  return true;
}
void Vehicle::disable_lights() {
  light_armed = false;
  manual_light.fill(false);
  blink.fill(false);
}
void Vehicle::ai_speaking(bool value, int64_t now) {
  speaking = value;
  speaking_until = value ? now + 1000 : 0;
}
void Vehicle::disconnect(ControlSource source, const std::string &id) {
  if (owner == source && session == id)
    stop("controller_disconnected");
  if (source == ControlSource::Voice)
    speaking = false;
}
void Vehicle::tick(int64_t now, bool wifi) {
  if (!wifi) {
    disarm("wifi_disconnected");
    return;
  }
  if (updating || estop || !armed) {
    rear.stop();
    front.stop();
  } else {
    if (moving() && now >= lease_until) {
      stop("heartbeat_timeout");
      return;
    }
    if (rear_until && now >= rear_until) {
      rear.stop();
      rear_until = 0;
    }
    if (front_until && now >= front_until) {
      front.stop();
      front_until = 0;
    }
    if (!moving() && owner != ControlSource::None) {
      stop("duration_finished");
      return;
    }
    if (last_tick < 0 || now - last_tick >= 20) {
      rear.tick(now);
      front.tick(now);
      last_tick = now;
    }
  }
  if (speaking && now >= speaking_until)
    speaking = false;
}
std::array<int, 2> Vehicle::output() const {
  return {config.invert_rear ? -rear.actual : rear.actual,
          config.invert_front ? -front.actual : front.actual};
}
int Vehicle::light_output(int64_t now, int group) const {
  if (group < 0 || group > 1 || config.light_gpio[group] < 0)
    return 0;
  if (!light_armed || estop || updating)
    return 0;
  bool on = manual_light[group] ||
            (group == 0 && config.auto_light && moving()) ||
            (group == 0 && config.speaking_blink && speaking);
  bool flashing =
      blink[group] || (group == 0 && config.speaking_blink && speaking);
  return on && (!flashing || (now / 250) % 2 == 0) ? brightness[group] : 0;
}
bool apply_phrase(Vehicle &v, const std::string &text, ControlSource src,
                  const std::string &session, uint32_t seq, int64_t now,
                  std::string &m) {
  std::string t = text;
  for (auto prefix :
       {std::string("Tèo ơi"), std::string("tèo ơi"), std::string("TÈO ƠI")})
    if (t.rfind(prefix, 0) == 0) {
      t = t.substr(prefix.size());
      break;
    }
  while (!t.empty() && (t.front() == ' ' || t.front() == ','))
    t.erase(0, 1);
  while (!t.empty() && (t.back() == ' ' || t.back() == '.' || t.back() == '!'))
    t.pop_back();
  for (char &ch : t)
    if (ch >= 'A' && ch <= 'Z')
      ch = char(ch - 'A' + 'a');
  if (t == "dừng lại" || t == "Dừng lại" || t == "STOP" || t == "stop") {
    v.emergency();
    m = "Đã khóa motor và đặt đầu ra motor về 0; không có cảm biến xác nhận xe "
        "đã đứng yên";
    return true;
  }
  int rear = 0, front = 0, duration = 3000;
  if (t == "tiến lên" || t == "Tiến lên" || t == "đi tới")
    rear = 1;
  else if (t == "lùi lại" || t == "Lùi lại")
    rear = -1;
  else if (t == "quay trái" || t == "Quay trái" || t == "xoay cụm bánh trước")
    front = -1;
  else if (t == "quay phải" || t == "Quay phải")
    front = 1;
  else if (t == "tiến trong 3 giây")
    rear = 1;
  else if (t == "vừa chạy vừa bật đèn") {
    if (!v.lights(true, false, 60, m))
      return false;
    rear = 1;
  } else if (t == "chạy nhanh lên" || t == "chạy chậm lại") {
    bool ok = v.adjust_speed(src, session, seq, t == "chạy nhanh lên" ? 5 : -5,
                             now, m);
    if (ok)
      m = "Đã đổi tốc độ mục tiêu trong giới hạn; không kéo dài thời lượng "
          "chạy";
    return ok;
  } else if (t == "bật đèn" || t == "tắt đèn" || t == "nhấp nháy đèn" ||
             t == "bật đèn sáng hơn" || t == "giảm độ sáng") {
    bool ok =
        v.lights(t != "tắt đèn", t == "nhấp nháy đèn",
                 t == "bật đèn sáng hơn" ? std::min(100, v.light_level() + 10)
                 : t == "giảm độ sáng"   ? std::max(0, v.light_level() - 10)
                                         : v.light_level(),
                 m);
    if (ok)
      m = "Đã cập nhật đầu ra đèn; chưa có phản hồi quang học";
    return ok;
  } else {
    m = "Lệnh ngoài danh sách cho phép; không điều khiển GPIO tùy ý";
    return false;
  }
  if(v.config.differential){int l=std::clamp(rear+front,-1,1),r=std::clamp(rear-front,-1,1);rear=l;front=r;duration=200;}
  bool ok = v.drive(src, session, seq, rear, front, duration, now, m);
  if (ok)
    m = "Đã nhận lệnh motor có giới hạn thời gian; không xác nhận góc/khoảng "
        "cách";
  return ok;
}
} // namespace teo
