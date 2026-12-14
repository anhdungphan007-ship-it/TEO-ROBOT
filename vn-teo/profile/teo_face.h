#pragma once
#include <cstddef>
#include <cstdint>
namespace TeoFace {
enum Screen { Auto, Face, Conversation, Radar, Motor, Clock, Player, System, Warning, Sleep };
bool Select(const char *name);
Screen Selection();
void Eye(int rgb, int gaze);
int EyeColor();
int EyeGaze();
enum Mode { Idle, Listening, Thinking, Speaking, Music, Error };
struct View {
  char text[512];
  unsigned revision;
  Mode mode;
  int level;
  int emotion;
  int64_t text_at;
};
void Text(const char *s);
void Priority(const char *s, int ms);
void State(Mode m);
void Emotion(const char *s);
void Pcm(const int16_t *data, size_t n) noexcept;
View Snapshot();
} // namespace TeoFace
