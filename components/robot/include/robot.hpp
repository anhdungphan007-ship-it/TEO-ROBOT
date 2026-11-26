#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
namespace teo {
enum class State { Disconnected, Simulation, Ready, Fault };
struct Pose {
  float x = 0, y = 0, heading = 0;
  bool valid = false;
};
struct EncoderManager {
  State state = State::Disconnected;
  int64_t left = 0, right = 0;
};
struct IMUManager {
  State state = State::Disconnected;
  float yaw = 0;
};
struct LidarManager {
  State state = State::Disconnected;
  std::vector<float> ranges;
};
struct ObstacleAvoidance {
  bool clear = false;
};
struct CliffDetection {
  bool clear = false;
};
struct Localization {
  Pose pose;
  State state = State::Disconnected;
};
struct SafetyManager {
  bool stopped = true, hardware_verified = false, localization_verified = false;
  bool allow_motion() const {
    return !stopped && hardware_verified && localization_verified;
  }
  void stop() { stopped = true; }
};
struct MotorController {
  State state = State::Simulation;
  int left = 0, right = 0;
  void stop() { left = right = 0; }
  // No GPIO operations exist in v0.1.0. Simulation output only.
};
struct Room {
  const char *id;
  const char *name;
};
inline constexpr Room rooms[] = {{"A", "Phòng bếp"},
                                 {"B", "Hành lang"},
                                 {"C", "Phòng khách"},
                                 {"E", "Phòng ngủ Dona"},
                                 {"F", "Phòng ngủ Cà phê"}};
struct MapManager {
  int width = 0, height = 0;
  float resolution = 0;
  bool calibrated = false;
  std::vector<uint8_t> cells;
  bool valid() const;
  std::vector<int> path(int start, int goal) const;
};
struct Navigation {
  State state = State::Simulation;
  std::string destination;
};
struct Robot {
  MotorController motor;
  EncoderManager encoders;
  IMUManager imu;
  LidarManager lidar;
  Localization localization;
  Navigation navigation;
  MapManager map;
  ObstacleAvoidance obstacles;
  CliffDetection cliff;
  SafetyManager safety;
  std::string command(const std::string &text);
  void stop();
};
struct Schedule {
  bool enabled = false;
  int minute = 1140, days = 127;
  std::string text = "Đến giờ học bài", room;
  int64_t last_day = -1, retry_at = 0;
  bool awaiting = false;
};
class Scheduler {
public:
  std::array<Schedule, 8> entries;
  std::vector<std::string> tick(int64_t epoch, int day_index, int weekday,
                                int minute);
  void acknowledge();
};
} // namespace teo
