#define TEO_HOST_TEST
#include "../profile/teo_motor.cc"
#include <iostream>
int main(int argc,char**){
 fail=argc>1;TeoMotor::Init();
 if(fail){assert(TeoMotor::Status().find("Lỗi driver")!=std::string::npos);return 0;}
 assert(period==10000);for(int i=0;i<4;i++){assert(gpios[i]==4+i);assert(pwm[i]==0);}
 assert(TeoMotor::BeginMaintenance(1));assert(!TeoMotor::BeginMaintenance(3));TeoMotor::EndMaintenance(3);assert(!TeoMotor::Idle());TeoMotor::EndMaintenance(1);assert(TeoMotor::Idle());
 TeoMotor::RegisterTools();TeoMotor::Session(true);TeoMotor::Listen(true);
 fake_now=2000;TeoMotor::Vad(true);fake_now=2020;TeoMotor::Stt("tiến lên");
 auto& tools=McpServer::GetInstance().tools;tools.at("self.motor.execute")(PropertyList{{std::to_string(TeoMotor::Ticket())}});
 // MCP must never generate motion from an old turn; fresh STT already executed it.
 auto generation=TeoMotor::Ticket();tools.at("self.motor.execute")(PropertyList());assert(generation==TeoMotor::Ticket());
 fake_now=2030;tick(nullptr);assert(pwm[0]>0&&pwm[1]==0&&pwm[2]>0&&pwm[3]==0);
 fake_now=2220;tick(nullptr);for(int p:pwm)assert(p==0);
 fake_now=2400;TeoMotor::Vad(true);TeoMotor::Stt("lùi lại");tools.at("self.motor.execute")(PropertyList{{std::to_string(TeoMotor::Ticket())}});
 fake_now=2410;tick(nullptr);assert(pwm[1]>0&&pwm[3]>0);TeoMotor::Session(false);for(int p:pwm)assert(p==0);
 TeoMotor::Session(true);TeoMotor::Listen(true);fake_now=4100;TeoMotor::Vad(true);TeoMotor::Stt("tiến hai giây");tools.at("self.motor.execute")(PropertyList{{std::to_string(TeoMotor::Ticket())}});
 fake_now=4300;tick(nullptr);TeoMotor::Speaker();tools.at("self.motor.stop")(PropertyList());for(int p:pwm)assert(p==0);
 fake_now=6100;TeoMotor::Vad(true);TeoMotor::Stt("tiến lên");tools.at("self.motor.execute")(PropertyList{{std::to_string(TeoMotor::Ticket())}});fail=true;fake_now=6110;tick(nullptr);for(int p:pwm)assert(p==0);
 assert(TeoMotor::Status().find("Lỗi driver")!=std::string::npos);
 std::cout<<"PASS actual driver against host HAL: pins, boot, PWM legs, timer, session loss, STOP, LEDC error\n";
}
