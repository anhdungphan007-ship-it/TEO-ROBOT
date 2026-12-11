#pragma once
#include <algorithm>
#include <cstdint>

namespace teo {
struct Avoid {
  enum class Phase { Forward, Left, Right, Aim, Turning, Center };
  enum class Step { Hold, Forward, LookLeft, LookRight, AimLeft, AimRight, TurnLeft, TurnRight, Center, Stop };
  struct Sample { int cm; int angle; int64_t at; int64_t servo_at; };
  Phase phase = Phase::Forward;
  int64_t entered = 0, last_sample = 0;
  int samples[3] = {};
  int count = 0, left = 0, right = 0;
  bool turn_left = false;
  static int Threshold(int duty) { return duty <= 40 ? 25 : duty <= 75 ? 40 : 60; }

  void Advance(Phase next, int64_t now) {
    phase = next;
    entered = now;
    count = 0;
  }
  Step Tick(int64_t now, Sample s, int threshold, bool wheels_stopped,
            int left_angle, int right_angle) {
    const bool fresh = s.cm >= 2 && s.cm <= 400 && s.at <= now &&
                       now - s.at <= 350 && s.at >= s.servo_at + 200;
    if (phase == Phase::Forward) {
      if (!fresh || s.angle != 90)
        return Step::Stop;
      if (s.cm >= threshold)
        return Step::Forward;
      Advance(Phase::Left, now);
      left = right = 0;
      return Step::LookLeft;
    }
    if (now - entered > 1800)
      return Step::Stop;
    if (phase == Phase::Aim) {
      if (!fresh || s.at <= entered || s.angle != (turn_left ? left_angle : right_angle))
        return Step::Hold;
      if (s.cm < threshold)
        return Step::Stop;
      Advance(Phase::Turning, now);
      return turn_left ? Step::TurnLeft : Step::TurnRight;
    }
    if (phase == Phase::Turning) {
      if (!fresh || s.cm < 25 || s.angle != (turn_left ? left_angle : right_angle))
        return Step::Stop;
      if (now - entered < 300)
        return Step::Hold;
      Advance(Phase::Center, now);
      return Step::Center;
    }
    const int expected = phase == Phase::Left ? left_angle :
                         phase == Phase::Right ? right_angle : 90;
    if (!wheels_stopped || !fresh || s.angle != expected ||
        s.at <= entered || s.at <= last_sample)
      return Step::Hold;
    last_sample = s.at;
    samples[count++] = s.cm;
    if (count < 3)
      return Step::Hold;
    std::sort(samples, samples + 3);
    const auto median = samples[1];
    if (phase == Phase::Left) {
      left = median;
      Advance(Phase::Right, now);
      return Step::LookRight;
    }
    if (phase == Phase::Right) {
      right = median;
      if (std::max(left, right) < threshold)
        return Step::Stop;
      // Center the sensor and validate the front before resuming forward.
      turn_left = left > right;
      Advance(Phase::Aim, now);
      return turn_left ? Step::AimLeft : Step::AimRight;
    }
    if (median < threshold)
      return Step::Stop;
    Advance(Phase::Forward, now);
    return Step::Forward;
  }
};
}
