#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
namespace teo_face {
constexpr int Width = 160, Height = 128, FooterY = 108, FooterH = 20;
constexpr int EyeLX = 29, EyeRX = 99, EyeY = 33, EyeW = 32, EyeH = 34,
              MouthX = 62, MouthY = 84, MouthW = 36;
inline int Envelope(const int16_t *data, size_t n) {
  if (!data || !n)
    return 0;
  uint32_t sum = 0;
  size_t count = 0;
  for (size_t i = 0; i < n; i += 4) {
    sum += data[i] < 0 ? -int(data[i]) : data[i];
    count++;
  }
  return std::min<uint32_t>(100, sum / std::max<size_t>(1, count) / 90);
}
constexpr bool Bounds() {
  return EyeLX - 14 >= 0 && EyeRX + 14 + EyeW <= Width &&
         EyeY + EyeH < FooterY && MouthX + MouthW <= Width &&
         MouthY + 16 < FooterY && FooterY + FooterH == Height;
}
static_assert(Bounds());
} // namespace teo_face
