#define TEO_HOST_TEST
#include "../profile/teo_motor.cc"
#include <iostream>
int main(int argc,char**){
 fail=argc>1;TeoMotor::Init();
 if(fail){assert(TeoMotor::Status().find("Lỗi driver")!=std::string::npos);return 0;}
 assert(period==10000);for(int i=0;i<4;i++){assert(gpios[i]==4+i);assert(pwm[i]==0);}
 assert(TeoMotor::BeginMaintenance(1));assert(!TeoMotor::BeginMaintenance(3));TeoMotor::EndMaintenance(3);assert(!TeoMotor::Idle());TeoMotor::EndMaintenance(1);assert(TeoMotor::Idle());
 assert(!TeoMotor::StartSerialDiagnostic(true, 20, 250));
 for (int hz : {500, 1000, 5000, 15000}) {
   fake_now += 160;
   assert(TeoMotor::StartSerialDiagnostic(true, 20, hz));
   assert(timer_hz == unsigned(hz));
   fake_now += 10;
   tick(nullptr);
   assert(pwm[0] > 0 && pwm[1] == 0 && pwm[2] == 0 && pwm[3] == 0);
   TeoMotor::Stop();
   assert(timer_hz == 500);
   for (int duty : pwm) assert(duty == 0);
 }
 fake_now += 160;
 assert(TeoMotor::StartSerialDiagnostic(true, true, true, 40, 500));
 fake_now += 10;
 tick(nullptr);
 assert(pwm[0] == 0 && pwm[1] > 0 && pwm[2] == 0 && pwm[3] > 0);
 TeoMotor::Stop();
 assert(timer_hz == 500);
 assert(TeoMotor::HandleSerial("TEO_MOTOR_LEFT 75 2000"));
 fake_now += 160;tick(nullptr);
 assert(pwm[0]==0 && pwm[1]>0 && pwm[2]>0 && pwm[3]==0);
 TeoMotor::Stop();
 assert(TeoMotor::HandleSerial("TEO_MOTOR_RIGHT 100 3000"));
 fake_now += 160;tick(nullptr);
 assert(pwm[0]>0 && pwm[1]==0 && pwm[2]==0 && pwm[3]>0);
 TeoMotor::Stop();
 assert(TeoMotor::HandleSerial("TEO_MOTOR_FORWARD 101 2000"));
 for(int p:pwm) assert(p==0);
 TeoMotor::RegisterTools();TeoMotor::Session(true);TeoMotor::Listen(true);
 fake_now=2800;TeoMotor::Vad(true);TeoMotor::Stt("unlock motor");
 TeoMotor::Vad(false);fake_now=2900;TeoMotor::Vad(true);fake_now=2920;TeoMotor::Stt("nhích lên");
 auto& tools=McpServer::GetInstance().tools;
 { TeoMotor::McpScope scope(TeoMotor::Ticket()); auto deadline=engine.deadline;
   auto response=tools.at("self.motor.execute")(PropertyList(TestProperty{"move forward"}));
   assert(response.find("STT đã chấp nhận")!=std::string::npos);assert(deadline==engine.deadline); }

 // MCP must never generate motion from an old turn; fresh STT already executed it.
 auto generation=TeoMotor::Ticket();tools.at("self.motor.execute")(PropertyList());assert(generation==TeoMotor::Ticket());
 fake_now=2930;tick(nullptr);assert(pwm[0]>0&&pwm[1]==0&&pwm[2]>0&&pwm[3]==0);
 for (int duty : {40, 75, 100}) {
   engine.left = duty;
   Write();
   assert(pwm[0] == (duty == 40 ? 409 : duty == 75 ? 767 : 1023));
 }
 fake_now=3120;tick(nullptr);for(int p:pwm)assert(p==0);
 fake_now=3300;TeoMotor::Vad(false);TeoMotor::Vad(true);TeoMotor::Stt("lùi lại");tools.at("self.motor.execute")(PropertyList(TestProperty{"move forward"}));
 fake_now=3310;tick(nullptr);assert(pwm[1]>0&&pwm[3]>0);TeoMotor::Session(false);for(int p:pwm)assert(p==0);
 TeoMotor::Session(true);TeoMotor::Listen(true);fake_now=4900;TeoMotor::Vad(false);TeoMotor::Vad(true);TeoMotor::Stt("mở khóa motor");
 fake_now=4910;TeoMotor::Vad(false);TeoMotor::Vad(true);TeoMotor::Stt("tiến hai giây");tools.at("self.motor.execute")(PropertyList(TestProperty{"move forward"}));
 fake_now=5000;tick(nullptr);TeoMotor::Speaker();tools.at("self.motor.stop")(PropertyList());for(int p:pwm)assert(p==0);
 fake_now=6700;TeoMotor::Vad(false);TeoMotor::Vad(true);TeoMotor::Stt("unlock motor");
 fake_now=6800;TeoMotor::Vad(false);TeoMotor::Vad(true);TeoMotor::Stt("tiến lên");tools.at("self.motor.execute")(PropertyList(TestProperty{"move forward"}));fail=true;fake_now=6810;tick(nullptr);for(int p:pwm)assert(p==0);
 assert(TeoMotor::Status().find("Lỗi driver")!=std::string::npos);
 std::cout<<"PASS actual driver against host HAL: pins, boot, PWM legs, timer, session loss, STOP, LEDC error\n";
}
