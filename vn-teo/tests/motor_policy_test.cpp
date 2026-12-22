#include "../profile/teo_motor_policy.h"
#include <cassert>
#include <iostream>
using namespace teo;
static void CommandAt(Engine& e,const char* text,int64_t t){e.Vad(t);assert(e.Stt(text,t+20));}
int main(){
 Engine e;assert(e.left==0&&e.right==0&&!e.Moving());assert(!e.Execute(e.generation,0));
 e.Session(true,0);e.Listen(true,0);
 assert(!e.Stt("tiến lên",500));e.Vad(100);assert(!e.Stt("tiến lên",2000));
 for(auto text:{"tiến lên?","không tiến lên","đừng tiến lên","nếu tiến lên","hãy nói tiến lên","\"tiến lên\"","tôi đã nói tiến lên","tiến lên được không","tiến lên rồi lùi lại","tiến 0 giây","tiến 9999999999999999999 giây","tốc độ 101%",""}) assert(Parse(text).action==Action::None);
 assert(Parse("Tèo ơi, tiến lên nhé.").action==Action::Forward);
 assert(Parse("xoay trái tại chỗ").action==Action::Left);
 assert(Parse("xoay phải tại chỗ").action==Action::Right);
 assert(Parse("Téo ơi, tiến 5 giây").ms==5000);
 assert(Parse("Tiến hai giây").ms==2000);assert(Parse("Lùi lại").action==Action::Backward);
 assert(Parse("tiến 65 giây").ms==65000);
 assert(Parse("Turn left for 15 seconds").ms==15000);
 assert(Parse("tiến lên").ms==-1 && Parse("lùi liên tục").ms==-1);
 CommandAt(e,"tiến lên",1900);assert(e.Execute(e.generation,1921));e.Stop(1922);
 CommandAt(e,"Mở khóa động cơ",1940);assert(!e.Execute(e.generation,1961,false));
 CommandAt(e,"Unlock motor",1970);assert(e.Execute(e.generation,1991));assert(!e.Moving());
 CommandAt(e,"nhích lên",2000);auto ticket=e.generation;assert(e.Execute(ticket,2050));assert(!e.Execute(ticket,2051));
 e.Tick(2060);assert(e.left==2&&e.right==2);for(int t=2070;t<2250;t+=10)e.Tick(t);assert(e.left==38&&e.right==38);
 e.Tick(2250);assert(!e.Moving()&&e.left==0&&e.right==0);
 CommandAt(e,"lùi một chút",2260);assert(e.Execute(e.generation,2290));e.Tick(2399);assert(e.left==0);e.Tick(2400);assert(e.left==-2);
 CommandAt(e,"tiến ba giây",2410);assert(!e.Execute(e.generation,2431));assert(e.deadline==2600); // never extends a running command
 e.Tick(2600);CommandAt(e,"tiến hai giây",2610);assert(e.Execute(e.generation,2631));e.Tick(2700);assert(e.Moving());
 CommandAt(e,"dừng ngay",2710);assert(!e.Moving()&&e.left==0);assert(!e.Execute(e.generation,2731));
 CommandAt(e,"tiến lên",2800);ticket=e.generation;e.Session(false,2821);assert(!e.Execute(ticket,2822));
 e.Session(true,2900);e.Listen(true,2900);assert(!e.Stt("tiến lên",4500));assert(!e.Execute(ticket,4500));
 CommandAt(e,"tiến lên",4600);ticket=e.generation;assert(!e.Execute(ticket,9621));
 e.Speaker(10000);e.Vad(10001);assert(!e.Stt("tiến lên",11000)); // own loudspeaker gate
 CommandAt(e,"tiến lên",12000);ticket=e.generation;e.Speaker(12021);assert(!e.Execute(ticket,12022));
 e.Listen(true,14000);CommandAt(e,"mở khóa motor",15800);assert(e.Execute(e.generation,15821));CommandAt(e,"tiến lên",16000);assert(!e.Stt("tiến lên",16030));assert(e.Execute(e.generation,16040));
 e.fault=true;e.Tick(16050);assert(!e.Moving()&&e.left==0);e.fault=false;
 e.trim_left=50;e.invert_right=true;
 CommandAt(e,"đặt tốc độ 40%",18000);assert(e.Execute(e.generation,18021));
 CommandAt(e,"đi nhanh hơn",18100);assert(e.Execute(e.generation,18121));assert(e.speed==75);
 CommandAt(e,"tiến lên",18200);assert(e.Execute(e.generation,18221));assert(e.target_left==37&&e.target_right==-75);
 for(int i=0;i<50;i++){e.Tick(18230+i);}
 assert(abs(e.left)<=75&&abs(e.right)<=75);
 auto deadline=e.deadline;
 CommandAt(e,"tốc độ 3",18290);assert(e.Execute(e.generation,18311));assert(e.deadline==deadline && e.target_right==-100);
 e.Tick(50000);assert(e.Moving());
 assert(e.Stt("Emergency stop",50100));assert(e.emergency&&!e.Moving());
 CommandAt(e,"unlock motor",50200);assert(!e.Execute(e.generation,50221));
 e.emergency=false;
 e.Stop(50300);assert(!e.Moving());
 e.inhibited=true;CommandAt(e,"tiến lên",50400);assert(!e.Execute(e.generation,50421));e.inhibited=false;
 e.Listen(false,51000);e.Vad(53000);assert(!e.Stt("tiến lên",53020));
 // Reproduce delayed STT after a TTS state header, before any physical DAC output.
 Engine late;late.Session(true,0);late.Listen(true,0);late.Vad(1800);assert(late.Stt("unlock motor",1810));assert(late.Execute(late.generation,1810));late.Vad(2000);late.Listen(false,2100);
 assert(late.Stt("tiến lên",2200));assert(late.Execute(late.generation,2200));late.Tick(2210);assert(late.left>0);
 Engine echo;echo.Session(true,0);echo.Listen(true,0);echo.Vad(2000);echo.Listen(false,2100);echo.Speaker(2150);assert(!echo.Stt("tiến lên",2200));
 Engine stale;stale.Session(true,0);stale.Listen(true,0);stale.Vad(2000);stale.Listen(false,2100);assert(!stale.Stt("tiến lên",3200));
 Engine no_vad;no_vad.Session(true,0);no_vad.Listen(true,0);no_vad.Listen(false,2100);assert(!no_vad.Stt("tiến lên",2200));
 Engine plan;
 plan.Session(true,0);plan.Listen(true,0);
 plan.Vad(1800);assert(!plan.Stt("chạy tới 3 giây rồi xoay trái",1810));
 auto seq=ParsePlan("move forward 3 seconds @75;turn left 1 second");
 assert(seq.count==2);
 auto id=plan.generation;
 assert(plan.ExecutePlan(seq,id,1820,true));
 assert(!plan.ExecutePlan(seq,id,1821,true));
 plan.Tick(1830);assert(plan.left==2&&plan.right==2);
 plan.Tick(4820);assert(plan.left==0&&plan.right==0);
 plan.Tick(4969);assert(plan.left==0);
 plan.Tick(4970);assert(plan.left<0&&plan.right>0);
 plan.Tick(5970);assert(!plan.Moving());
 assert(!MotorIntent("chạy lên được không")&&!MotorIntent("không chạy"));
 assert(!ParsePlan("move forward;turn left").count);
 plan.Vad(6200);assert(!plan.Stt("chạy tới nhanh",6210));
 assert(!plan.ExecutePlan(seq,plan.generation,6220,false));
 assert(!plan.Moving());
 std::cout<<"PASS: boot, grammar, VAD/echo, replay, session, PWM/cap/ramp, independent deadline, STOP, reversal, calibration\n";
}
