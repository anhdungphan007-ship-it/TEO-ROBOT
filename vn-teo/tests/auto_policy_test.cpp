#include "../profile/teo_auto_policy.h"
#include "../profile/teo_full_policy.h"
#include <cassert>
using namespace teo_auto;
int main(){
 static_assert(teo_full::PinUnique());
 Navigator n;
 Input i{false,false,false,false,-1,-1,-1};
 assert(n.Tick(0,i)==Output::None && n.state==State::Off);
 i.enabled=true; assert(n.Tick(0,i)==Output::CenterServo);
 i={true,true,true,false,70,70,1000};
 assert(n.Tick(1000,i)==Output::Forward);
 i.moving=true;i.stamp=1050;i.cm=65;i.raw=30;
 assert(n.Tick(1050,i)==Output::LeftServo);
 i={true,false,true,false,70,70,1100};
 assert(n.Tick(1100,i)==Output::None); // pre-settle cannot be used
 i.stamp=1350;assert(n.Tick(1350,i)==Output::RightServo);
 i.cm=i.raw=20;i.stamp=1700;assert(n.Tick(1700,i)==Output::CenterServo);
 i.safe=true;i.cm=i.raw=25;i.stamp=2800;assert(n.Tick(2800,i)==Output::TurnLeft);
 i.moving=true;i.stamp=3000;assert(n.Tick(3000,i)==Output::None);
 i.moving=false;i.stamp=3300;assert(n.Tick(3300,i)==Output::CenterServo);
 i.cm=i.raw=65;i.stamp=4400;assert(n.Tick(4400,i)==Output::Forward);
 i.fresh=false;assert(n.Tick(4410,i)==Output::Abort);
 i.enabled=false;assert(n.Tick(4420,i)==Output::None);
 i.enabled=true;assert(n.Tick(4430,i)==Output::CenterServo);
 assert(n.Tick(6300,i)==Output::Abort); // no valid return
 n={}; i={true,true,true,false,25,25,1000};
 assert(n.Tick(0,i)==Output::CenterServo);
 assert(n.Tick(1000,i)==Output::LeftServo);
 i.safe=false;i.cm=i.raw=15;i.stamp=1350;assert(n.Tick(1350,i)==Output::RightServo);
 i.cm=i.raw=29;i.stamp=1700;assert(n.Tick(1700,i)==Output::Abort);
 assert(n.Tick(2200,i)==Output::None && n.state==State::Blocked);
 assert(n.Tick(2700,i)==Output::CenterServo);
}
