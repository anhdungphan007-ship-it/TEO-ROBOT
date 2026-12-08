#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
namespace teo_media {
inline bool Ready(bool playing, bool downloading, size_t bytes,
                  size_t minimum) {
  return !playing || !downloading || bytes >= minimum;
}
constexpr size_t RadioCapacity = 8192, MaxDecodedBytes = 16384;
inline bool AppendFits(size_t used, size_t incoming) {
  return used <= RadioCapacity && incoming <= RadioCapacity - used;
}
inline bool DecoderProgress(int available, int consumed) {
  return consumed > 0 && consumed <= available;
}
inline bool OutputGrowth(size_t old_size, size_t needed) {
  return needed > old_size && needed <= MaxDecodedBytes;
}
inline int Envelope(const int16_t *pcm, size_t n) {
  if (!pcm || !n)
    return 0;
  uint32_t sum = 0;
  size_t count = 0;
  for (size_t i = 0; i < n; i += 4) {
    sum += pcm[i] < 0 ? -int(pcm[i]) : pcm[i];
    count++;
  }
  return std::min<uint32_t>(100, sum / std::max<size_t>(1, count) / 90);
}
} // namespace teo_media
