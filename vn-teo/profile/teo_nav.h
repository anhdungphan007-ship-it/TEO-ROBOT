#pragma once
#include <cstdint>

namespace teo {
enum class RunMode { Idle, Manual, Auto, Scan, Emergency, Sleep };
struct Sweep {
  int cm[9]{};
  int64_t measured[9]{};
  // A corridor needs two contiguous clear observations. Bias toward the
  // preceding choice to avoid oscillating between nearly equivalent openings.
  int Choose(int minimum, int previous) const {
    int best = -1, score = -1;
    for (int i = 1; i <= 7; ++i) {
      if (cm[i] < minimum) continue;
      const int neighbor = cm[i-1] > cm[i+1] ? cm[i-1] : cm[i+1];
      if (neighbor < minimum) continue;
      const int clearance = neighbor < cm[i] ? neighbor : cm[i];
      const int deviation = i < 4 ? 4 - i : i - 4;
      const int value = (clearance > 120 ? 120 : clearance) - 12 * deviation +
                        (i == previous ? 8 : 0);
      if (best < 0 || value > score) {
        best = i;
        score = value;
      }
    }
    return best;
  }
};
inline int GuardCm(int duty) { return duty <= 40 ? 25 : duty <= 75 ? 35 : 45; }
inline bool Clear(int cm, int64_t age, int duty) {
  return age >= 0 && age <= 260 && cm >= GuardCm(duty) && cm <= 400;
}
} // namespace teo
