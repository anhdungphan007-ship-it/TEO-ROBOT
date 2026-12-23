#pragma once
#include <cstddef>
#include <cstdint>
namespace TeoFace {
enum Mode { Idle, Listening, Thinking, Speaking, Moving, Blocked, Disconnected, Error };
struct View {
  char text[512];
  unsigned revision;
  Mode mode;
  int level;
  int emotion;
  int64_t text_at;
  int servo=90,distance=-1;bool blocked=true,online=false,moving=false;
};
void Text(const char *s);
void Telemetry(int servo,int distance,bool blocked,bool online,bool moving);
void Priority(const char *s, int ms);
void State(Mode m);
void Emotion(const char *s);
void Pcm(const int16_t *data, size_t n) noexcept;
void ServoMotion();
bool ServoSettling();
View Snapshot();
} // namespace TeoFace
