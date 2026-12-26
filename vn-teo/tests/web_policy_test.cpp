#define TEO_HOST_TEST
#include "../profile/teo_motor.cc"
#include "../profile/teo_web_policy.h"
int main(){
 using namespace teo_web;
 Pairing p;p.Reset("12345678");assert(!p.Authorize("wrong","aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));assert(p.Authorize("12345678","aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));assert(!p.Authorize("12345678","bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"));
 LeaseOrder l;assert(l.Press(1));assert(l.Hold(1));l.Release(2);assert(!l.Hold(1));assert(!l.Press(2));assert(l.Press(3));l.Release(2);assert(l.Hold(3));l.Release(3);assert(!l.Hold(3));
 assert(Parse("press 2 31").action==Action::Press);assert(Parse("release 31").seq==31);assert(Parse("hold 0").action==Action::Invalid);assert(Parse("speed 1").value==1);assert(Parse("speed 100").value==100);assert(Parse("speed 101").action==Action::Invalid);
 TeoMotor::Init();assert(TeoMotor::WebPress(0));fake_now=10;tick(nullptr);assert(pwm[0]>0&&pwm[2]>0);
 fake_now=200;assert(TeoMotor::WebRenew());assert(TeoMotor::SetSpeed(75));assert(engine.target_left==75);
 fake_now=649;tick(nullptr);assert(TeoMotor::Moving());fake_now=650;tick(nullptr);assert(!TeoMotor::Moving());for(int d:pwm)assert(!d);assert(!TeoMotor::WebRenew());
 assert(TeoMotor::WebPress(1));TeoMotor::WebRelease();for(int d:pwm)assert(!d);
 assert(TeoMotor::AutoEnable());TeoMotor::WebRelease();assert(TeoMotor::AutoEnabled());TeoMotor::EmergencyStop();assert(!TeoMotor::AutoEnabled());assert(!TeoMotor::WebPress(0));assert(!TeoMotor::AutoEnable());TeoMotor::ResetEmergency();assert(TeoMotor::WebPress(0));Disconnect(nullptr,WIFI_EVENT,0,nullptr);assert(!TeoMotor::Moving());assert(!TeoMotor::WebRenew());
}
