#pragma once
#include <cstddef>
#include <cstdint>
#include "teo_display_policy.h"
namespace TeoFace {
enum Mode { Idle, Listening, Thinking, Speaking, Music, Error };
struct View {
  char text[512];
  unsigned revision;
  Mode mode;
  int level;
  int emotion;
  int64_t text_at;
};
bool Select(const char *page);
Page Selection();
bool Style(const char *action);
int EyeColor();
int EyeLook();
void PublishDisplay(int page, unsigned frames);
unsigned DisplayValue();
void Text(const char *s);
void Priority(const char *s, int ms);
void State(Mode m);
void Emotion(const char *s);
void Pcm(const int16_t *data, size_t n) noexcept;
View Snapshot();
} // namespace TeoFace
