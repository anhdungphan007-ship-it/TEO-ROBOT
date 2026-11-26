#include "robot.hpp"
#include <cassert>
#include <iostream>
int main() {
  teo::Robot r;
  assert(!r.safety.allow_motion());
  r.command("Đi tới");
  assert(r.motor.left == 30);
  assert(!r.safety.allow_motion());
  r.command("Dừng lại");
  assert(!r.motor.left && !r.motor.right && r.safety.stopped);
  r.command("Đi đến phòng Dona");
  assert(!r.navigation.destination.empty());
  r.stop();
  assert(r.navigation.destination.empty());
  teo::MapManager m;
  m.width = 3;
  m.height = 3;
  m.resolution = 0.1f;
  m.calibrated = true;
  m.cells = {0, 1, 0, 0, 1, 0, 0, 0, 0};
  auto path = m.path(0, 2);
  assert(path.size() == 7);
  for (auto p : path)
    assert(m.cells[p] == 0);
  assert(m.path(-1, 2).empty());
  assert(m.path(0, 1).empty());
  m.cells[7] = 1;
  assert(m.path(0, 2).empty());
  m.calibrated = false;
  assert(m.path(0, 0).empty());
  teo::Scheduler s;
  auto &e = s.entries[0];
  e.enabled = true;
  e.minute = 1140;
  e.days = 2;
  e.text = "Học bài";
  assert(s.tick(0, 0, 1, 1140).empty());
  assert(s.tick(1800000000, 20000, 2, 1140).empty());
  assert(s.tick(1800000000, 20000, 1, 1140).size() == 1);
  assert(s.tick(1800000001, 20000, 1, 1140).empty());
  assert(s.tick(1800000299, 20000, 1, 1144).empty());
  assert(s.tick(1800000300, 20000, 1, 1145).size() == 1);
  assert(s.tick(1800000600, 20000, 1, 1150).empty());
  assert(s.tick(1800086400, 20001, 1, 1140).size() == 1);
  s.acknowledge();
  assert(s.tick(1800086700, 20001, 1, 1145).empty());
  std::cout
      << "PASS: simulation stop, motion lock, A* obstacles/bounds/calibration, "
         "scheduler time/day/dedup/retry/ack\n";
}
