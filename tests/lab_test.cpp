#include "lab.hpp"
#include <cassert>
#include <limits>
#include <iostream>
int main(){
 teo::Lab l;std::string error;
 for(auto w:l.wheels)assert(w.pwm==0);
 assert(l.drive({30,30,30,30},100));l.tick(100);l.tick(100100);assert(l.wheels[0].ticks>0);
 l.tick(1500100);for(auto w:l.wheels)assert(w.pwm==0);
 l.emergency();assert(!l.drive({30,30,30,30},2000000));l.reset_emergency();for(auto w:l.wheels)assert(w.pwm==0);
 l.input.distance=10;assert(!l.drive({30,30,30,30},2000000));l.input.distance=100;
 l.input.line=false;assert(!l.drive({30,30,30,30},2000000));l.input.line=true;
 l.input.battery=5;assert(!l.drive({30,30,30,30},2000000));l.input.battery=100;
 l.input.gain[0]=0.5;assert(l.drive({40,40,40,40},2000000));l.tick(2100000);assert(l.wheels[0].speed==20);assert(l.wheels[1].speed==40);
 l.input.distance=0;l.tick(2150000);for(auto w:l.wheels)assert(w.pwm==0);l.input.distance=100;
 auto c=l.config;c.mode=teo::LabMode::Hardware;l.configure(c);assert(!l.drive({40,40,40,40},2200000));
 c.mode=teo::LabMode::Hybrid;c.devices[3].real=true;l.configure(c);assert(!l.drive({40,40,40,40},2200000));
 c.devices[3].real=false;c.devices[13].real=true;l.configure(c);assert(!l.drive({40,40,40,40},2200000));
 c.devices[13].real=false;c.devices[3].enabled=false;l.configure(c);assert(!l.drive({40,40,40,40},2200000));
 c={};c.devices[0].pins[0]=19;assert(!teo::Lab::validate(c,error));c.devices[0].pins[0]=35;assert(!teo::Lab::validate(c,error));
 c.devices[0].pins[0]=1;c.devices[1].pins[0]=1;assert(!teo::Lab::validate(c,error));c.devices[1].pins[0]=2;assert(teo::Lab::validate(c,error));
 c={};l.configure(c);l.input.distance=std::numeric_limits<float>::quiet_NaN();assert(!l.drive({40,40,40,40},2200000));
 assert(!l.drive({101,0,0,0},2200000));assert(l.drive({0,0,0,0},2200000));
 std::cout<<"PASS lab: boot stop, timeout, latched emergency, obstacle/line/battery, per-wheel mismatch, modes fail closed, GPIO validation, invalid input\n";
}
