#include "vehicle.hpp"
#include <cassert>
#include <iostream>
using namespace teo;
static void ticks(Vehicle &v, int start, int end) {
  for (int t = start; t <= end; t += 20)
    v.tick(t, true);
}
int main() {
  Vehicle v;
  std::string e;
  assert(!v.drive(ControlSource::Phone, "a", 1, 1, 0, 3000, 0, e));
  assert(!v.arm(false, true, true, e));
  assert(!v.arm(true, false, true, e));
  assert(!v.arm(true, true, false, e));
  assert(v.arm(true, true, true, e));
  v.release(ControlSource::Phone, "late", 9);
  assert(!v.drive(ControlSource::Phone, "late", 8, 1, 0, 3000, 0, e));
  assert(v.drive(ControlSource::Phone, "a", 1, 1, 0, 3000, 0, e));
  ticks(v, 0, 100);
  assert(v.rear.actual == 30 && v.front.actual == 0);
  assert(!v.drive(ControlSource::Voice, "b", 1, -1, 0, 3000, 100, e));
  assert(v.rear.target == 30);
  assert(!v.drive(ControlSource::Phone, "a", 1, -1, 0, 3000, 100, e));
  assert(v.drive(ControlSource::Phone, "a", 2, -1, 0, 3000, 100, e));
  ticks(v, 120, 220);
  assert(v.rear.actual == 0);
  ticks(v, 240, 340);
  assert(v.rear.actual == 0);
  assert(v.heartbeat(ControlSource::Phone, "a", 340));
  ticks(v, 360, 500);
  assert(v.rear.actual < 0);
  v.release(ControlSource::Phone, "a", 4);
  assert(!v.moving());
  assert(!v.drive(ControlSource::Phone, "a", 3, 1, 0, 3000, 510, e));
  assert(v.drive(ControlSource::Phone, "a", 5, 1, 0, 3000, 520, e));
  v.tick(971, true);
  assert(!v.moving() && v.reason == "heartbeat_timeout");
  assert(v.drive(ControlSource::Phone, "a", 6, 0, 1, 3000, 1000, e));
  ticks(v, 1000, 1180);
  assert(v.front.actual > 0);
  v.tick(1200, true);
  assert(!v.moving());
  assert(!v.drive(ControlSource::Phone, "a", 7, 1, 1, 3000, 1300, e));
  assert(!v.drive(ControlSource::Phone, "a", 8, 1, 0, 3001, 1300, e));
  assert(v.drive(ControlSource::Phone, "a", 9, 1, 0, 3000, 1300, e));
  v.tick(1320, false);
  assert(!v.armed && !v.moving());
  assert(v.arm(true, true, true, e));
  assert(v.drive(ControlSource::Voice, "voice", 1, 1, 0, 3000, 1400, e));
  assert(v.drive(ControlSource::Phone, "a", 10, -1, 0, 3000, 1420, e));
  assert(v.owner == ControlSource::Phone);
  v.emergency();
  assert(v.estop && !v.armed && !v.moving());
  assert(!v.arm(true, true, true, e));
  v.clear_emergency();
  assert(!v.armed && !v.estop);
  auto c = v.config;
  c.rear_speed = 51;
  assert(!v.configure(c, e));
  c.rear_speed = 50;
  c.light_gpio = {4, 5};
  c.invert_rear = true;
  assert(v.configure(c, e));
  assert(!v.arm_lights(true, false, true, true, e));
  assert(v.arm_lights(true, true, true, true, e));
  assert(v.lights(true, false, 80, e, 0));
  assert(v.lights(true, false, 20, e, 1));
  assert(v.light_output(0, 0) == 80 && v.light_output(0, 1) == 20);
  v.disable_lights();
  assert(v.light_output(0) == 0);
  assert(v.arm(true, true, true, e));
  assert(v.drive(ControlSource::Phone, "new", 1, 1, 0, 3000, 1500, e));
  ticks(v, 1500, 1900);
  assert(v.output()[0] == -50);
  v.begin_update();
  assert(v.updating_now() && !v.armed && !v.moving());
  assert(!v.arm(true, true, true, e));
  v.finish_update();
  assert(!v.armed);
  assert(!apply_phrase(v, "gpio 42 on", ControlSource::Voice, "z", 1, 0, e));
  assert(
      apply_phrase(v, "Tèo ơi, dừng lại.", ControlSource::Voice, "z", 2, 0, e));
  assert(v.estop);

  // Standalone motor tests use the actual safety/lease logic, never arbitrary GPIO.
  Vehicle diagnostic;
  assert(!diagnostic.test_motor(ControlSource::Phone, "test", 1, 0, 1, 30, 200, 0, e));
  assert(diagnostic.arm(true, true, true, e));
  assert(!diagnostic.test_motor(ControlSource::Phone, "test", 1, 2, 1, 30, 200, 0, e));
  assert(!diagnostic.test_motor(ControlSource::Phone, "test", 1, 0, 0, 30, 200, 0, e));
  assert(!diagnostic.test_motor(ControlSource::Phone, "test", 1, 0, 1, 51, 200, 0, e));
  assert(!diagnostic.test_motor(ControlSource::Phone, "test", 1, 0, 1, 30, 401, 0, e));
  assert(diagnostic.test_motor(ControlSource::Phone, "test", 1, 0, 1, 40, 300, 0, e));
  ticks(diagnostic, 0, 160);
  assert(diagnostic.rear.actual == 40 && diagnostic.front.actual == 0);
  assert(diagnostic.config.rear_speed == 30); // test PWM does not persist configuration
  assert(!diagnostic.test_motor(ControlSource::Phone, "test", 2, 1, 1, 30, 200, 160, e));
  diagnostic.tick(300, true);
  assert(!diagnostic.moving());
  assert(!diagnostic.test_motor(ControlSource::Phone, "test", 1, 1, 1, 30, 200, 320, e));
  assert(diagnostic.test_motor(ControlSource::Phone, "test", 2, 1, 1, 30, 400, 320, e));
  ticks(diagnostic, 320, 480);
  assert(diagnostic.rear.actual == 0 && diagnostic.front.actual == 30);
  diagnostic.tick(520, true); // front_ms remains capped at 200 ms
  assert(!diagnostic.moving());
  diagnostic.emergency();
  assert(!diagnostic.test_motor(ControlSource::Phone, "test", 3, 0, 1, 30, 200, 540, e));

  Vehicle voice_cap;
  auto voice_config=voice_cap.config;voice_config.front_ms=500;
  assert(voice_cap.configure(voice_config,e));assert(voice_cap.arm(true,true,true,e));
  assert(voice_cap.drive(ControlSource::Voice,"cap",1,0,1,3000,0,e));
  ticks(voice_cap,0,180);assert(voice_cap.front.actual>0);
  voice_cap.tick(200,true);assert(!voice_cap.moving());
  assert(voice_cap.drive(ControlSource::Phone,"manual",1,0,1,400,300,e));
  ticks(voice_cap,300,600);assert(voice_cap.front.actual>0);
  voice_cap.tick(700,true);assert(!voice_cap.moving());
  std::cout
      << "PASS vehicle: boot locks, confirmations, speed cap/ramp, reversal "
         "gap, replay barrier, ownership, heartbeat, front pulse, Wi-Fi loss, "
         "STOP, inversion, lights, OTA and closed vocabulary\n";
}
