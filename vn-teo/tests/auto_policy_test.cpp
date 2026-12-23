#include "../profile/teo_auto_policy.h"
#include "../profile/teo_full_policy.h"
#include <cassert>
#include <iostream>
using namespace teo_auto;
int main(){
 static_assert(teo_full::PinUnique());
 Navigator n;
 auto tick=[&](int64_t t,int cm,int raw,bool safe=true,bool moving=false,bool fresh=true,int64_t stamp=-1){
   return n.Tick(t,{true,safe,fresh,moving,cm,raw,stamp<0?t:stamp});
 };
 assert(n.Tick(0,{false,false,false,false,-1,-1,-1})==Output::None);
 assert(tick(0,-1,-1,false)==Output::CenterServo);
 assert(tick(1000,70,70)==Output::Forward);
 assert(tick(1050,65,30,true,true)==Output::Brake && n.state==State::Stop);
 assert(tick(1100,30,30,true,true)==Output::Brake);
 assert(tick(1200,30,30)==Output::LeftServo);
 assert(tick(1300,70,70,false)==Output::None);
 assert(tick(1500,70,70,false)==Output::CenterServo);
 assert(tick(1800,25,25,false)==Output::RightServo);
 assert(tick(2100,45,45,false)==Output::None && n.state==State::Think);
 assert(tick(2110,45,45,false)==Output::CenterServo);
 assert(tick(3200,25,25)==Output::TurnLeft);
 assert(tick(3400,25,25,true,true)==Output::None);
 assert(tick(3600,65,65)==Output::CenterServo);
 assert(tick(4700,65,65)==Output::Forward);
 assert(tick(4710,65,10,false,true)==Output::Brake);
 assert(tick(4860,10,10,false)==Output::LeftServo);
 assert(tick(5160,70,70,false)==Output::CenterServo);
 assert(tick(5460,10,10,false)==Output::RightServo);
 assert(tick(5760,70,70,false)==Output::None);
 assert(tick(5770,70,70,false)==Output::CenterServo && n.state==State::Wait);
 assert(tick(6000,70,70)==Output::None);
 assert(tick(7770,70,70)==Output::CenterServo);
 assert(tick(8870,70,70)==Output::Forward);
 assert(tick(8880,-1,-1,false,true,false)==Output::Brake && n.state==State::Recovery);
 assert(tick(8890,-1,-1,false)==Output::CenterServo && n.state==State::Wait);
 assert(tick(10890,70,70)==Output::CenterServo);
 assert(tick(11990,70,70)==Output::Forward);
 assert(tick(12000,70,70,true,true,true,11500)==Output::Brake); // stale data despite fresh flag
 assert(n.Tick(12010,{false,false,false,false,-1,-1,-1})==Output::None && n.state==State::Off);
 n={};assert(tick(0,70,70)==Output::CenterServo);
 assert(tick(1000,25,25)==Output::Brake);
 assert(tick(1150,25,25)==Output::LeftServo);
 assert(tick(1450,20,20,false)==Output::CenterServo);
 assert(tick(1750,25,25,false)==Output::RightServo);
 assert(tick(2050,80,80,false)==Output::None);
 assert(tick(2060,80,80,false)==Output::CenterServo);
 assert(tick(3160,25,25)==Output::TurnRight);
 assert(tick(3200,10,10,false,true)==Output::Brake && n.state==State::Recovery);
 assert(tick(3210,10,10,false)==Output::CenterServo);
 assert(tick(5210,-1,-1,false,false,false)==Output::CenterServo);
 assert(tick(7720,-1,-1,false,false,false)==Output::Brake);
 n={};assert(tick(0,80,80)==Output::CenterServo);assert(tick(1000,80,80)==Output::Forward);
 for(int t=1050;t<=5050;t+=50)assert(tick(t,80,80,true,true)==Output::Forward);
 assert(tick(5100,25,25,true,true)==Output::Brake);
 assert(tick(5250,25,25)==Output::LeftServo);
 assert(tick(5550,20,20)==Output::CenterServo);
 assert(tick(5850,25,25)==Output::RightServo);
 assert(tick(6150,22,22)==Output::None);
 assert(tick(6160,22,22)==Output::CenterServo&&n.state==State::ReverseCenter);
 assert(tick(7300,25,25)==Output::Reverse&&n.reverse_ms==2000&&n.forward_ms==0);
 assert(tick(7400,25,25,true,true)==Output::None);
 assert(tick(7450,-1,-1,false,true,false)==Output::Brake&&n.state==State::Recovery);
 static_assert(AutoDuty(100)==75 && AvoidForDuty(75)==47);
 std::cout<<"PASS: forward, raw 30/10, left/center/right, both turns, verify, blocked wait/retry, ECHO/stale, cancel\n";
}
