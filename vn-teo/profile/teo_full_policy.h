#pragma once
#include <algorithm>
#include <cstdint>
namespace teo_full {
struct Button {
  bool previous = false, held = false;
  int64_t changed = 0, down_at = 0;
  bool stable = false;
  // raw LOW stops motor separately, before debounce.
  int Tick(bool down, int64_t now) {
    if (down != previous) {
      previous = down;
      changed = now;
    }
    if (now - changed >= 30 && down != stable) {
      stable = down;
      if (down) {
        down_at = now;
        held = false;
      } else if (!held)
        return 1;
    }
    if (stable && !held && now - down_at >= 2000) {
      held = true;
      return 2;
    }
    return 0;
  }
};
inline int ServoDuty(int angle) {
  angle = std::clamp(angle, 30, 150);
  return (1000 + angle * 1000 / 180) * 16383 / 20000;
}
inline bool SafeRange(int cm, int64_t age, bool enabled) {
  return !enabled || (cm > 10 && cm <= 400 && age >= 0 && age <= 350);
}
constexpr bool PinUnique() {
  constexpr int p[] = {4,  5,  6,  7, 17, 15, 16, 13, 18, 8,
                       12, 11, 10, 9, 14, 21, 39, 40, 38};
  for (unsigned i = 0; i < sizeof(p) / sizeof(p[0]); i++)
    for (unsigned j = i + 1; j < sizeof(p) / sizeof(p[0]); j++)
      if (p[i] == p[j])
        return false;
  return true;
}
} // namespace teo_full
