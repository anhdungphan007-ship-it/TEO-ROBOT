#include "vehicle.hpp"
#include <cassert>
int main(){teo::Vehicle v;auto c=v.config;c.differential=true;c.rear_speed=c.front_speed=20;c.startup_pwm=50;c.startup_ms=200;c.ramp_step=10;std::string e;assert(v.configure(c,e));assert(v.arm(true,true,true,e));assert(v.drive(teo::ControlSource::Phone,"kick",1,1,1,400,0,e));for(int t=0;t<=100;t+=20)v.tick(t,true);assert(v.output()[0]==50);for(int t=120;t<=260;t+=20)v.tick(t,true);assert(v.output()[0]==20);v.emergency();assert(v.output()[0]==0&&!v.armed);c.startup_pwm=101;assert(!v.configure(c,e));}
