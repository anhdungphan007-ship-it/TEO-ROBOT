#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace teo {
class PcmRate {
 public:
  static constexpr size_t MaxInputSamples = 8192;
  static bool Valid(int hz) { return hz >= 8000 && hz <= 96000; }

  void Reset() { in_ = out_ = filled_ = 0; sum_ = 0; }

  size_t OutputSize(size_t samples, int input, int output) const {
    if (!samples || samples > MaxInputSamples || !Valid(input) || !Valid(output))
      return 0;
    const size_t prefix = input == in_ && output == out_ ? filled_ : 0;
    return (prefix + samples * size_t(output)) / size_t(input);
  }

  size_t Convert(const uint8_t* bytes, size_t samples, int input, int output,
                 int16_t* pcm, size_t capacity) {
    if (!bytes || !samples || samples > MaxInputSamples || !Valid(input) ||
        !Valid(output) || capacity < OutputSize(samples, input, output) ||
        (capacity && !pcm))
      return 0;
    if (input != in_ || output != out_) {
      Reset();
      in_ = input;
      out_ = output;
    }
    if (input == output) {
      std::memcpy(pcm, bytes, samples * sizeof(int16_t));
      return samples;
    }
    size_t written = 0;
    for (size_t i = 0; i < samples; ++i) {
      int16_t sample;
      std::memcpy(&sample, bytes + i * sizeof(sample), sizeof(sample));
      int ticks = out_;
      while (ticks) {
        const int use = std::min(ticks, in_ - filled_);
        sum_ += int64_t(sample) * use;
        filled_ += use;
        ticks -= use;
        if (filled_ == in_) {
          pcm[written++] = int16_t(sum_ / in_);
          filled_ = 0;
          sum_ = 0;
        }
      }
    }
    return written;
  }

 private:
  int in_ = 0, out_ = 0, filled_ = 0;
  int64_t sum_ = 0;
};
}
