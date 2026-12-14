#pragma once
#include <algorithm>
#include <cstdint>

namespace teo {
enum class NavMode { Idle, Manual, Auto, Scan, Avoid, Emergency, Sleep };
struct ServoConfig {
  int low = 30, high = 150, min_us = 1000, max_us = 2000;
  bool Valid() const {
    return low >= 10 && low <= 70 && high >= 110 && high <= 170 &&
           min_us >= 900 && min_us <= 1300 && max_us >= 1700 && max_us <= 2100;
  }
  int Sector(int index) const {
    return index <= 4 ? high - (high - 90) * index / 4
                      : 90 - (90 - low) * (index - 4) / 4;
  }
  int Pulse(int degrees) const {
    return min_us + std::clamp(degrees, low, high) * (max_us - min_us) / 180;
  }
};

struct EchoSample {
  int cm = -1;
  int64_t at = 0;
  bool Fresh(int64_t now, int64_t max_age = 260) const {
    return cm >= 2 && cm <= 400 && at > 0 && now >= at && now - at <= max_age;
  }
};
inline int Clearance(int duty) { return duty <= 40 ? 25 : duty <= 75 ? 35 : 45; }
inline int SafeDuty(EchoSample front, int64_t now, int requested) {
  if (!front.Fresh(now)) return 0;
  return std::min(requested, front.cm >= 45 ? 100 : front.cm >= 35 ? 75 :
                             front.cm >= 25 ? 40 : 0);
}
struct Sweep {
  EchoSample samples[9];
  int Choose(int64_t now, int required, int last) const {
    int best = -1, best_score = -100;
    for (int i = 1; i <= 7; ++i) {
      if (!samples[i].Fresh(now, 6500) || samples[i].cm < required) continue;
      int neighbor = 0;
      for (int j : {i - 1, i + 1})
        if (samples[j].Fresh(now, 6500)) neighbor = std::max(neighbor, samples[j].cm);
      if (neighbor < required) continue;
      const int distance = i > 4 ? i - 4 : 4 - i;
      const int score = std::min({samples[i].cm, neighbor, 120}) - 14 * distance +
                        (last == i ? 8 : 0);
      if (score > best_score) { best = i; best_score = score; }
    }
    return best;
  }
};
} // namespace teo
