#define TEO_HOST_TEST
#define TEO_HOST_SENSOR_TEST
namespace TeoFull {
 inline bool clear=true,near=false,hard=false;
 inline const char* MotionBlock(){return clear&&!hard?nullptr:"test block";}
 inline bool HardMotionBlock(){return hard;}
 inline bool MotionAllowed(){return !MotionBlock();}
 inline bool FrontNear(){return near;}
}
#include "../profile/teo_motor.cc"
int main(){
 TeoMotor::Init();
 assert(!TeoMotor::AutoEnabled());
 for(int duty:pwm)assert(duty==0);
 assert(TeoMotor::AutoEnable());
 assert(TeoMotor::AutoDrive(0));
 fake_now=10;tick(nullptr);
 assert(pwm[0]>0&&pwm[2]>0&&pwm[1]==0&&pwm[3]==0);
 TeoMotor::Session(false);assert(TeoMotor::AutoEnabled());
 assert(pwm[0]>0&&pwm[2]>0);
 assert(!TeoMotor::StartSerialDiagnostic(true,20,500));
 assert(TeoMotor::HandleSerial("TEO_MOTOR_BACKWARD 100 1000"));
 assert(TeoMotor::AutoDrive(0));
 TeoMotor::AutoBrake();for(int duty:pwm)assert(duty==0);
 assert(TeoMotor::AutoEnabled());
 assert(TeoMotor::AutoDrive(-1));
 fake_now=170;tick(nullptr);
 assert(pwm[1]>0&&pwm[2]>0&&pwm[0]==0&&pwm[3]==0);
 TeoMotor::RegisterTools();
 McpServer::GetInstance().tools.at("self.motor.stop")(PropertyList());
 assert(!TeoMotor::AutoEnabled());for(int duty:pwm)assert(duty==0);
 assert(!TeoMotor::AutoDrive(0));
 assert(TeoMotor::AutoEnable());assert(TeoMotor::AutoDrive(0));
 TeoMotor::Stt("dừng khẩn cấp");
 assert(!TeoMotor::AutoEnabled());assert(!TeoMotor::AutoEnable());
 TeoMotor::ResetEmergency();assert(TeoMotor::AutoEnable());
 assert(TeoMotor::AutoDrive(0));
 TeoFull::clear=false;fake_now=180;tick(nullptr);
 assert(TeoMotor::AutoEnabled());for(int duty:pwm)assert(duty==0);
 assert(!TeoMotor::AutoDrive(0));
 TeoFull::clear=true;TeoFull::near=true;assert(!TeoMotor::AutoDrive(0));
 TeoFull::near=false;assert(TeoMotor::AutoDrive(0));
 fake_now=1000;tick(nullptr);
 assert(!TeoMotor::AutoEnabled());for(int duty:pwm)assert(duty==0);
 assert(TeoMotor::AutoEnable());assert(TeoMotor::AutoDrive(0));
 fake_now=1010;tick(nullptr);TeoFull::hard=true;fake_now=1020;tick(nullptr);
 assert(!TeoMotor::AutoEnabled());for(int duty:pwm)assert(duty==0);
 TeoFull::hard=false;assert(TeoMotor::AutoEnable());assert(TeoMotor::AutoDrive(0));
 fake_now=1100;tick(nullptr);TeoMotor::Stop();stuck_readback=true;
 fake_now=1110;tick(nullptr);fake_now=1140;tick(nullptr);
 assert(!TeoMotor::AutoEnable());for(int duty:pwm)assert(duty==0);
}
