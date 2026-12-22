#define TEO_HOST_TEST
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
 fake_now=1000;tick(nullptr);
 assert(!TeoMotor::AutoEnabled());for(int duty:pwm)assert(duty==0);
}
