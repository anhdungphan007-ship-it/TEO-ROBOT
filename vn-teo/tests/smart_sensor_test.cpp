#include "../profile/teo_face_policy.h"
#include "../profile/teo_full_policy.h"
#include "../profile/teo_motor_policy.h"
#include "../profile/teo_sensor_policy.h"
#include <cassert>
#include <iostream>
using namespace teo_sensor;
static void Clear(Guard &g, int64_t start, int cm = 30) {
  for (int t = 0; t <= 1000; t += 200) {
    g.Sample(cm, start + t);
    g.Tick(start + t, true);
  }
}
int main() {
  // All permutations/duplicates, including one/two-sample warmup.
  for (int a = 11; a <= 16; ++a)
    for (int b = 11; b <= 16; ++b)
      for (int c = 11; c <= 16; ++c) {
        Guard filter;
        filter.Sample(a, 0);
        assert(filter.cm == a);
        filter.Sample(b, 1);
        assert(filter.cm == std::max(a, b));
        filter.Sample(c, 2);
        int reference[3] = {a, b, c};
        std::sort(reference, reference + 3);
        assert(filter.cm == reference[1]);
        reference[0] = a; reference[1] = b; reference[2] = c;
        for (int t = 3; t < 80; ++t) {
          const int raw = 11 + (t * 37) % 390;
          reference[t % 3] = raw;
          int ordered[3] = {reference[0], reference[1], reference[2]};
          std::sort(ordered, ordered + 3);
          filter.Sample(raw, t);
          assert(filter.cm == ordered[1]);
          assert(filter.count == 3 && filter.next < 3);
        }
      }
  for (unsigned bad : {3u, 4u, ~0u}) {
    Guard filter;
    filter.next = bad;
    filter.Sample(30, 0);
    assert(filter.block == Block::Unknown && filter.measured == -1);
    assert(filter.next == 0 && filter.count == 0);
  }
  for (unsigned bad : {4u, ~0u}) {
    Guard filter;
    filter.count = bad;
    filter.Sample(30, 0);
    assert(!filter.Allowed(0, true) && filter.measured == -1);
    assert(filter.next == 0 && filter.count == 0);
  }

  Guard g;
  assert(!g.Allowed(0, true));
  assert(g.block == Block::Unknown);
  for (int t = 0; t < 1000; t += 200) {
    g.Sample(20, t);
    assert(!g.Tick(t, true));
    assert(!g.Allowed(t, true));
  }
  g.Sample(20, 1000);
  assert(g.Tick(1000, true));
  assert(g.Allowed(1000, true));
  assert(!g.Tick(1001, true));
  // Every speed tier obeys the same raw10cm stop; no filter can average it
  // away.
  for (int duty : {40, 75, 100}) {
    Guard r;
    Clear(r, 1000);
    assert(r.Allowed(2000, true));
    teo::Engine e;
    e.online = true;
    e.speed = duty;
    e.command.action = teo::Action::Forward;
    e.command.ms = -1;
    e.grant = true;
    e.grant_until = 10000;
    assert(e.Execute(e.generation, 2010, r.Allowed(2010, true)));
    e.Tick(2020);
    assert(e.Moving());
    r.Sample(10, 2021);
    r.Tick(2021, true);
    assert(!r.Allowed(2021, true));
    e.Stop(2021);
    assert(e.left == 0 && e.right == 0 && !e.Moving());
    Clear(r, 2030, 40);
    assert(r.Allowed(3030, true));
    e.Tick(3040);
    assert(!e.Moving()); // never replay old command
    e.emergency = true;
    r.Sample(9, 3050);
    r.Tick(3050, true);
    Clear(r, 3100);
    assert(r.Allowed(4100, true));
    assert(e.emergency);
    e.grant = true;
    e.grant_until = 10000;
    assert(!e.Execute(e.generation, 4120, r.Allowed(4120, true)));
  }
  Guard r;
  Clear(r, 0);
  assert(r.Allowed(1000, true));
  assert(!r.Allowed(1351, true));
  r.Tick(1351, true);
  assert(r.block == Block::Unknown);
  r.Sample(0, 1400);
  assert(r.block == Block::Unknown);
  r.Sample(401, 1500);
  assert(!r.Allowed(1500, true));
  Clear(r, 2000, 11);
  assert(r.Allowed(3000, true));
  r.Sample(8, 3010);
  assert(!r.Allowed(3010, true));
  // Any error, uncentered head or stale sample restarts the entire1s release
  // interval.
  r.Invalid();
  r.Sample(30, 3100);
  r.Tick(3100, true);
  r.Sample(30, 3300);
  r.Tick(3300, true);
  r.Invalid();
  for (int t = 3400; t < 4400; t += 200) {
    r.Sample(30, t);
    r.Tick(t, true);
    assert(!r.Allowed(t, true));
  }
  r.Sample(30, 4400);
  assert(r.Tick(4400, true));
  assert(r.Allowed(4400, true));
  r.Tick(4410, false);
  assert(!r.Allowed(4410, true));
  assert(!r.Allowed(1000, true)); // time must not move backwards
  assert(PupilShift(30) == -14 && PupilShift(90) == 0 && PupilShift(150) == 14);
  assert(teo_face::Bounds());
  Greeting boot;
  assert(!boot.Ready(5000, true, true, true));
  assert(!boot.Ready(8000, false, true, true));
  assert(boot.Ready(8000, true, true, true));
  boot.Tried(8000, true);
  assert(!boot.Ready(90000, true, true, true));
  assert(!boot.Offline(20000, false));
  assert(boot.Offline(30000, false));
  assert(!boot.Offline(90000, false));
  Greeting retry;
  retry.Tried(8000, false);
  assert(!retry.Ready(9000, true, true, true));
  assert(retry.Ready(18000, true, true, true));
  retry.Tried(18000, false);
  retry.Tried(28000, false);
  assert(!retry.Ready(50000, true, true, true));
  teo_full::Button key;
  assert(key.Tick(true, 0) == 0);
  assert(key.Tick(true, 30) == 0);
  assert(key.Tick(true, 2030) == 2);
  assert(key.Tick(false, 2040) == 0);
  assert(key.Tick(false, 2070) == 0);
  std::cout
      << "PASS10cm raw stop allPWM tiers,1s valid release, "
         "noise/stale/fault/servo fail-closed, no replay/emergency unlock, "
         "one-shot greeting/reconnect/fallback, landscape bounds/button hold\n";
}
