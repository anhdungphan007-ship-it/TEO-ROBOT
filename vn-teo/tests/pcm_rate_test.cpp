#include "../profile/teo_pcm_rate.h"
#include <cassert>

int main() {
  teo::PcmRate rate;
  const int16_t source[] = {1000, 3000, -32768, 32766};
  auto* bytes = reinterpret_cast<const uint8_t*>(source);
  int16_t out[6] = {};
  assert(rate.Convert(bytes, 4, 0, 24000, out, 6) == 0);
  assert(rate.Convert(bytes, 4, 48000, 0, out, 6) == 0);
  assert(rate.Convert(bytes, 4, 48000, 24000, out, 1) == 0);
  assert(rate.Convert(bytes, 1, 48000, 24000, nullptr, 0) == 0);
  assert(rate.OutputSize(3, 48000, 24000) == 2);
  assert(rate.Convert(bytes + 2, 3, 48000, 24000, out, 2) == 2);
  assert(out[0] == 2000 && out[1] == -1);
  rate.Reset();
  assert(rate.Convert(bytes, 4, 24000, 24000, out, 4) == 4);
  assert(out[0] == source[0] && out[3] == source[3]);
  assert(rate.Convert(bytes, 2, 8000, 24000, out, 6) == 6);
  assert(out[0] == 1000 && out[2] == 1000 && out[3] == 3000);
  assert(rate.Convert(bytes, 8193, 48000, 24000, out, 6) == 0);
}
