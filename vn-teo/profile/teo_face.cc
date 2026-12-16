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
TeoFace::View v = {"TÈO v1.2.5", 1, TeoFace::Idle, 0, 0, 0};
std::atomic<int> level{0}, eye_color{-1}, eye_look{0};
std::atomic<TeoFace::Page> page{TeoFace::Auto};
std::atomic<unsigned> display_stats{0};
std::atomic<int64_t> pcm_at{0};
} // namespace
namespace TeoFace {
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
bool Select(const char *text) {
  const char *names[] = {"auto","face","radar","motor","clock","music","system","warning","sleep"};
  for (int i = 0; i < 9; ++i)
    if (!strcmp(names[i], text)) { page = static_cast<Page>(i); return true; }
  return false;
}
Page Selection() { return page; }
int EyeColor() { return eye_color; }
int EyeLook() { return eye_look; }
void PublishDisplay(int current, unsigned fps) { display_stats = (fps << 8) | current; }
unsigned DisplayValue() { return display_stats; }
bool Style(const char *a) {
  if (!strcmp(a,"blue")) eye_color = 0x29d9ed;
  else if (!strcmp(a,"red")) eye_color = 0xf87171;
  else if (!strcmp(a,"yellow")) eye_color = 0xfacc15;
  else if (!strcmp(a,"left")) eye_look = -6;
  else if (!strcmp(a,"right")) eye_look = 6;
  else if (!strcmp(a,"center")) eye_look = 0;
  else {
    const char *names[] = {"neutral","happy","laugh","sad","angry","surprised",
      "confused","thinking","listening","speaking","sleepy","sleep","wink",
      "playful","excited","worried","warning","love"};
    for (int i=0;i<18;++i) if (!strcmp(names[i],a)) {
      std::lock_guard<std::mutex> l(mu); v.emotion=i; return true;
    }
    return false;
  }
  return true;
}
void Emotion(const char *s) {
  if (s && !Style(s)) Style("neutral");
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
