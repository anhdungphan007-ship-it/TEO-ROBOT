#include "../profile/teo_avoid.h"
#include "../profile/teo_motor_policy.h"
#include <cassert>

int main() {
  using Step = teo::Avoid::Step;
  teo::Avoid avoid;
  assert(avoid.Tick(1000, {-1, 90, 990, 200}, 25, false, 150, 30) == Step::Stop);
  assert(avoid.Tick(1000, {20, 90, 990, 200}, 25, false, 150, 30) == Step::LookLeft);
  assert(avoid.Tick(1250, {80, 150, 1250, 1000}, 25, true, 150, 30) == Step::Hold);
  assert(avoid.Tick(1310, {5, 150, 1310, 1000}, 25, true, 150, 30) == Step::Hold);
  assert(avoid.Tick(1370, {81, 150, 1370, 1000}, 25, true, 150, 30) == Step::LookRight);
  for (int i = 1; i <= 2; ++i)
    assert(avoid.Tick(1570+60*i, {12, 30, 1570+60*i, 1370}, 25, true, 150, 30) == Step::Hold);
  assert(avoid.Tick(1750, {13, 30, 1750, 1370}, 25, true, 150, 30) == Step::AimLeft);
  assert(avoid.Tick(2010, {79, 150, 2010, 1750}, 25, true, 150, 30) == Step::TurnLeft);
  assert(avoid.Tick(2050, {-1, 150, 2050, 1750}, 25, false, 150, 30) == Step::Stop);
  auto c = teo::Parse("tien 5 giay toc do 2");
  assert(c.action == teo::Action::Forward && c.level == 2 && c.ms == 5000);
  assert(teo::Parse("tốc độ 3").level == 3);
  assert(teo::Parse("không tiến lên tốc độ 3").action == teo::Action::None);
  teo::Engine e;
  assert(e.speed == 40 && !e.auto_enabled);
  assert(e.StartDiagnostic(true, true, false, 100, 1000, 5000));
  assert(e.target_left == 100 && e.target_right == 100);
  e.Stop(1010);
  assert(!e.StartDiagnostic(true, true, false, 100, 1200, 5001));
}
