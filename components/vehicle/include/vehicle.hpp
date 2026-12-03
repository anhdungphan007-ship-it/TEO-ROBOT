#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
namespace teo {
enum class ControlSource { None, Phone, Voice };
struct VehicleConfig {
  int startup_pwm=0,startup_ms=150,ramp_step=5;
  bool differential = false; // v4 fixed wiring; rear/front internally mean left/right
  int rear_speed = 30, front_speed = 30, front_ms = 200;
  bool invert_rear = false, invert_front = false, combined_calibrated = false;
  bool auto_light = false, speaking_blink = false;
  std::array<int, 2> light_gpio{{-1, -1}};
};
struct Axis {
  int target = 0, actual = 0;
  int startup_pwm=0,startup_ms=150,ramp_step=5;
  int64_t pulse_start=-1;
  int64_t zero_since = -1;
  int last_sign = 0;
  void stop();
  void tick(int64_t now);
};
class Vehicle {
  int64_t last_tick = -1, lease_until = 0, rear_until = 0, front_until = 0;
  int64_t speaking_until = 0;
  std::map<std::string, uint32_t> sequences;
  std::string session;
  std::array<bool, 2> blink{{false, false}}, manual_light{{false, false}};
  bool speaking = false, updating = false;
  std::array<int, 2> brightness{{60, 60}};

public:
  VehicleConfig config;
  Axis rear, front;
  bool armed = false, light_armed = false, estop = false;
  ControlSource owner = ControlSource::None;
  std::string reason = "boot_disarmed";
  bool configure(const VehicleConfig &, std::string &error);
  bool arm(bool wiring, bool wheels, bool pins_ok, std::string &error);
  void disarm(const std::string &why);
  void stop(const std::string &why = "user_stop");
  void release(ControlSource, const std::string &id, uint32_t sequence);
  void emergency();
  void clear_emergency();
  void begin_update();
  void finish_update();
  bool claim(ControlSource source, const std::string &id, uint32_t sequence,
             int64_t now, std::string &error);
  bool heartbeat(ControlSource source, const std::string &id, int64_t now);
  bool drive(ControlSource, const std::string &id, uint32_t sequence,
             int rear_direction, int front_direction, int duration_ms,
             int64_t now, std::string &error);
  bool test_motor(ControlSource, const std::string &id, uint32_t sequence,
                  int axis, int direction, int percent, int duration_ms,
                  int64_t now, std::string &error);
  bool adjust_speed(ControlSource source, const std::string &id,
                    uint32_t sequence, int delta, int64_t now,
                    std::string &error);
  int light_level(int group = 0) const {
    return group >= 0 && group < 2 ? brightness[group] : 0;
  }
  bool lights(bool enable, bool flash, int level, std::string &error,
              int group = 0);
  bool arm_lights(bool voltage, bool polarity, bool resistor, bool pins_ok,
                  std::string &error);
  void disable_lights();
  void ai_speaking(bool value, int64_t now);
  void disconnect(ControlSource, const std::string &id);
  void tick(int64_t now, bool wifi_connected);
  std::array<int, 2> output() const;
  int light_output(int64_t now, int group = 0) const;
  bool moving() const {
    return rear.target || rear.actual || front.target || front.actual;
  }
  bool updating_now() const { return updating; }
};
// Closed command vocabulary shared by text UI and MCP; never accepts arbitrary
// GPIO.
bool apply_phrase(Vehicle &, const std::string &text, ControlSource,
                  const std::string &session, uint32_t sequence, int64_t now,
                  std::string &message);
} // namespace teo
