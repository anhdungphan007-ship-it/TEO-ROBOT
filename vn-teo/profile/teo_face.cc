#include "teo_face.h"
#include "teo_media_policy.h"
#include <atomic>
#include <cstring>
#include <esp_timer.h>
#include <mutex>
namespace {
std::mutex mu;
char priority_text[512] = {};
int64_t priority_until = 0;
TeoFace::View v = {"TÈO v1.2.3", 1, TeoFace::Idle, 0, 0, 0};
std::atomic<int> level{0}, rgb{-1}, gaze{0};
std::atomic<TeoFace::Screen> requested{TeoFace::Auto};
std::atomic<int64_t> pcm_at{0};
} // namespace
namespace TeoFace {
bool Select(const char *name) {
  const char *names[] = {"auto","face","conversation","radar","motor","clock","music","system","warning","sleep"};
  for (int i = 0; i < 10; ++i) if (!strcmp(name, names[i])) {
    requested = static_cast<Screen>(i);
    return true;
  }
  return false;
}
Screen Selection() { return requested; }
void Eye(int color, int direction) { rgb = color; gaze = direction; }
int EyeColor() { return rgb; }
int EyeGaze() { return gaze; }

void Text(const char *s) {
  if (!s || !*s)
    return;
  std::lock_guard<std::mutex> l(mu);
  char b[512];
  size_t n = strnlen(s, 511);
  while (n && ((static_cast<unsigned char>(s[n]) & 0xc0) == 0x80))
    n--;
  memcpy(b, s, n);
  b[n] = 0;
  for (size_t i = 0; i < n; i++)
    if (b[i] == '\n' || b[i] == '\r')
      b[i] = ' ';
  if (strcmp(v.text, b)) {
    memcpy(v.text, b, n + 1);
    v.revision++;
  }
  v.text_at = esp_timer_get_time() / 1000;
}
void Priority(const char *s, int ms) {
  std::lock_guard<std::mutex> l(mu);
  size_t n = strnlen(s, 511);
  while (n && ((static_cast<unsigned char>(s[n]) & 0xc0) == 0x80))
    n--;
  memcpy(priority_text, s, n);
  priority_text[n] = 0;
  for (size_t i = 0; i < n; i++)
    if (priority_text[i] == '\n')
      priority_text[i] = ' ';
  priority_until = esp_timer_get_time() / 1000 + ms;
}
void State(Mode m) {
  std::lock_guard<std::mutex> l(mu);
  v.mode = m;
}
void Emotion(const char *s) {
  if (!s)
    return;
  std::lock_guard<std::mutex> l(mu);
  v.emotion = strstr(s, "happy") || strstr(s, "laugh") ? 1
              : strstr(s, "sad") || strstr(s, "cry")   ? 2
              : strstr(s, "angry")                     ? 3
              : strstr(s, "sleep")                     ? 4
              : strstr(s, "surpris")                 ? 5
              : strstr(s, "confus")                  ? 6
              : strstr(s, "curious")                 ? 7
                                                       : 0;
}
void Pcm(const int16_t *data, size_t n) noexcept {
  level = teo_media::Envelope(data, n);
  pcm_at = esp_timer_get_time() / 1000;
}
View Snapshot() {
  std::lock_guard<std::mutex> l(mu);
  auto out = v;
  if (esp_timer_get_time() / 1000 < priority_until) {
    memcpy(out.text, priority_text, sizeof(out.text));
    out.text_at = esp_timer_get_time() / 1000;
  }
  out.level =
      esp_timer_get_time() / 1000 - pcm_at.load() < 180 ? level.load() : 0;
  return out;
}
} // namespace TeoFace
