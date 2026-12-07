#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
namespace teo_stream {
// Apple HLS AAC begins each segment with an ID3 timestamp tag.
struct Id3Aac {
  std::array<uint8_t, 10> head{};
  size_t used = 0, skip = 0;
  bool ready = false;
  template <class Sink> bool Feed(const uint8_t *p, size_t n, Sink sink) {
    if (!ready) {
      while (n && used < 10) {
        head[used++] = *p++;
        n--;
      }
      if (used < 10)
        return true;
      ready = true;
      if (head[0] == 'I' && head[1] == 'D' && head[2] == '3') {
        for (int i = 6; i < 10; i++)
          if (head[i] & 128)
            return false;
        skip = (size_t(head[6]) << 21) | (size_t(head[7]) << 14) |
               (size_t(head[8]) << 7) | head[9];
        if (head[5] & 16)
          skip += 10;
        if (skip > 65536)
          return false;
      } else if (!sink(head.data(), 10))
        return false;
    }
    size_t drop = std::min(skip, n);
    skip -= drop;
    p += drop;
    n -= drop;
    return !n || sink(p, n);
  }
};
struct TsAac {
  std::array<uint8_t, 188> packet{};
  size_t used = 0;
  int pid = -1;
  int remaining = -1;
  template <class Sink> bool Feed(const uint8_t *data, size_t n, Sink sink) {
    for (size_t i = 0; i < n; i++) {
      if (!used && data[i] != 0x47)
        continue;
      packet[used++] = data[i];
      if (used != 188)
        continue;
      used = 0;
      auto p = packet.data();
      if (p[1] & 0x80)
        continue;
      int id = ((p[1] & 31) << 8) | p[2], af = (p[3] >> 4) & 3;
      size_t at = 4;
      if (!(af & 1))
        continue;
      if (af & 2)
        at += 1 + p[4];
      if (at >= 188)
        continue;
      if (p[1] & 0x40) {
        if (at + 9 <= 188 && p[at] == 0 && p[at + 1] == 0 && p[at + 2] == 1 &&
            (p[at + 3] & 0xe0) == 0xc0) {
          pid = id;
          int len = (p[at + 4] << 8) | p[at + 5];
          size_t header = 9 + p[at + 8];
          remaining = len ? len - 3 - p[at + 8] : -1;
          at += header;
        } else if (id == pid) {
          remaining = 0;
          continue;
        }
      }
      if (id != pid || at >= 188 || remaining == 0)
        continue;
      size_t count = 188 - at;
      if (remaining > 0)
        count = std::min<size_t>(count, remaining);
      if (count && !sink(p + at, count))
        return false;
      if (remaining > 0)
        remaining -= count;
    }
    return true;
  }
};
} // namespace teo_stream
