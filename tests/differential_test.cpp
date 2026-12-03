#include "vehicle.hpp"
#include <cassert>
#include <string>
int main(){
 teo::Vehicle v;auto c=v.config;c.differential=true;c.rear_speed=c.front_speed=100;std::string e;
 assert(v.configure(c,e));assert(!v.armed);assert(v.arm(true,true,true,e));
 assert(v.drive(teo::ControlSource::Phone,"test",1,1,1,3000,0,e));
 for(int t=0;t<400;t+=20)v.tick(t,true);
 assert(v.output()[0]==100&&v.output()[1]==100);
 v.tick(451,true);assert(!v.moving());assert(v.reason=="heartbeat_timeout");
 assert(!v.drive(teo::ControlSource::Phone,"test",1,1,1,200,500,e));
 assert(v.drive(teo::ControlSource::Phone,"test",2,-1,1,200,500,e));
 v.tick(520,true);assert(v.output()[0]==0); // reverse dead time
 v.tick(701,true);assert(!v.moving());
 v.emergency();assert(!v.armed);assert(!v.drive(teo::ControlSource::Voice,"ai",1,1,1,200,800,e));
 c.light_gpio={4,-1};assert(!v.configure(c,e));c.light_gpio={-1,-1};c.front_speed=101;assert(!v.configure(c,e));
 c.front_speed=c.rear_speed=0;assert(v.configure(c,e));v.clear_emergency();assert(v.arm(true,true,true,e));assert(v.drive(teo::ControlSource::Phone,"zero",1,1,1,200,900,e));v.tick(920,true);assert(!v.moving());
 c.front_speed=c.rear_speed=20;assert(v.configure(c,e));assert(v.arm(true,true,true,e));assert(v.drive(teo::ControlSource::Phone,"lease",1,1,-1,3000,1000,e));v.tick(1020,true);v.tick(1040,false);assert(!v.armed&&!v.moving());
 assert(v.arm(true,true,true,e));v.begin_update();assert(!v.armed&&!v.moving());assert(!v.arm(true,true,true,e));
}
