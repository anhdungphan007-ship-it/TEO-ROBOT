#pragma once
#include <algorithm>
#include <cstdint>
namespace teo_sensor {
constexpr int StopCm = 10, MaxCm = 400, MinCm = 2;
constexpr int64_t StaleMs = 350, ClearMs = 1000, SettleMs = 200;
constexpr int64_t IdlePingMs = 200, MovingPingMs = 60, EchoTimeoutUs = 30000;
enum class Block { Unknown, Obstacle, Clear };
struct Guard {
  int cm = -1, raw_cm = -1;
  int history[3] = {};
  unsigned count = 0, next = 0;
  int64_t measured = -1, clear_since = -1;
  Block block = Block::Unknown;
  void Invalid() {
    measured = -1;
    cm = raw_cm = -1;
    count = next = 0;
    clear_since = -1;
    block = Block::Unknown;
  }
  void Sample(int raw, int64_t now) {
    if (raw < MinCm || raw > MaxCm || next >= 3 || count > 3) {
      Invalid();
      return;
    }
    raw_cm = raw;
    measured = now;
    history[next] = raw;
    next = (next + 1) % 3;
    if (count < 3)
      count++;
    int sorted[3] = {history[0], history[1], history[2]};
    // Bounded compare/swap network: only initialized sample slots participate.
    const auto swap_if_greater = [](int &a, int &b) {
      if (a > b) {
        const int tmp = a;
        a = b;
        b = tmp;
      }
    };
    if (count >= 2)
      swap_if_greater(sorted[0], sorted[1]);
    if (count == 3) {
      swap_if_greater(sorted[1], sorted[2]);
      swap_if_greater(sorted[0], sorted[1]);
    }
    // Preserve the original upper median for two samples.
    cm = count == 1 ? sorted[0] : sorted[1];
    // Never average away a near reading; safety uses raw AND filtered values.
    if (raw <= StopCm) {
      cm = raw;
      block = Block::Obstacle;
      clear_since = -1;
      return;
    }
    if (cm <= StopCm) {
      block = Block::Obstacle;
      clear_since = -1;
      return;
    }
    if (clear_since < 0)
      clear_since = now;
  }
  bool Tick(int64_t now, bool centered) {
    const auto old = block;
    if (!centered || measured < 0 || now < measured ||
        now - measured > StaleMs) {
      Invalid();
      return false;
    }
    if (raw_cm <= StopCm || cm <= StopCm) {
      block = Block::Obstacle;
      clear_since = -1;
    } else if (clear_since >= 0 && now - clear_since >= ClearMs)
      block = Block::Clear;
    return old != Block::Clear && block == Block::Clear;
  }
  bool Allowed(int64_t now, bool centered) const {
    return centered && block == Block::Clear && measured >= 0 &&
           now >= measured && now - measured <= StaleMs && cm > StopCm &&
           raw_cm > StopCm;
  }
};
// Boot/session-independent one-shot. Transport acceptance is not proof of TTS
// playback.
struct Greeting {
  bool sent = false, fallback = false;
  unsigned attempts = 0;
  int64_t retry_at = 0;
  bool Ready(int64_t now, bool online, bool idle, bool range_ready) {
    return !sent && attempts < 3 && online && idle && range_ready &&
           now >= 6000 && now >= retry_at;
  }
  void Tried(int64_t now, bool accepted) {
    attempts++;
    sent = accepted;
    retry_at = now + 10000;
  }
  bool Offline(int64_t now, bool online) {
    if (!fallback && !online && now >= 30000) {
      fallback = true;
      return true;
    }
    return false;
  }
};
constexpr int PupilShift(int servo) {
  return (std::clamp(servo, 30, 150) - 90) * 14 / 60;
}
} // namespace teo_sensor
