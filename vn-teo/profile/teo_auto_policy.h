#pragma once
#include <cstdint>
namespace teo_auto {
constexpr int AvoidCm=30, StopCm=10, TurnClearCm=15, Duty=60, TurnDuty=60, ReverseDuty=40, TurnMs=400, PulseMs=250;
constexpr int64_t ScanDeadline=1800, SettleMs=250, RetryMs=2000, CooldownMs=5000;
constexpr int AvoidForDuty(int duty){return 30+(duty>40?(duty-40)/2:0);}
constexpr bool SpeedValid(int duty){return duty>=40&&duty<=100&&duty%5==0;}
constexpr int AutoDuty(int duty){return duty>75?75:duty;}
enum class State { Off, Center, Forward, Stop, LeftScan, CenterScan, RightScan, Think, Recenter, Turn, Verify, ReverseCenter, Reverse, Recovery, Wait };
enum class Output { None, Brake, Forward, LeftServo, RightServo, CenterServo, TurnLeft, TurnRight, Reverse, Abort };
struct Input { bool enabled, safe, fresh, moving; int cm, raw; int64_t stamp; int avoid=AvoidCm; };
struct Navigator {
 State state=State::Off;
 int left=-1,center=-1,right=-1;
 int64_t since=0,scan_begin=0,last_tick=0,forward_ms=0,reverse_ms=0;
 bool turn_left=false;
 unsigned attempts=0;
 void Enter(State s,int64_t now){state=s;since=now;}
 Output Recover(int64_t now){forward_ms=reverse_ms=0;Enter(State::Recovery,now);return Output::Brake;}
 bool Valid(const Input& i,int64_t now)const{
   return i.fresh && i.stamp>=0 && i.stamp<=now && now-i.stamp<=350 &&
          i.cm>=2 && i.cm<=400 && i.raw>=2 && i.raw<=400;
 }
 bool New(const Input& i,int64_t now)const{return Valid(i,now)&&i.stamp>=since+SettleMs;}
 static int Near(const Input& i){return i.cm<i.raw?i.cm:i.raw;}
 Output Tick(int64_t now,const Input& i){
   if(!i.enabled){Enter(State::Off,now);forward_ms=reverse_ms=0;return Output::None;}
   const int64_t dt=now>=last_tick&&now-last_tick<=100?now-last_tick:0;last_tick=now;
   if(state==State::Off){left=center=right=-1;attempts=0;forward_ms=reverse_ms=0;Enter(State::Center,now);return Output::CenterServo;}
   if(now<since)return Recover(now);
   if(state==State::Forward){
     if(i.moving&&Valid(i,now)&&i.safe&&Near(i)>StopCm)forward_ms=forward_ms+dt>4000?4000:forward_ms+dt;
     if(!Valid(i,now)){forward_ms=0;return Recover(now);}
     if(Near(i)<=i.avoid || !i.safe){Enter(State::Stop,now);return Output::Brake;}
     return Output::Forward;
   }
   if(state==State::Reverse){
     if(!Valid(i,now)||!i.safe||Near(i)<=StopCm)return Recover(now);
     if(i.moving)return Output::None;
     Enter(State::Verify,now);return Output::CenterServo;
   }
   if(state==State::Turn){
     if(!Valid(i,now) || !i.safe || Near(i)<=StopCm)return Recover(now);
     if(i.moving)return Output::None;
     if(now-since<TurnMs)return Recover(now);
     Enter(State::Verify,now);return Output::CenterServo;
   }
   if(state==State::Recovery){
     if(i.moving)return Output::Brake;
     Enter(State::Wait,now);return Output::CenterServo;
   }
   if(state==State::Wait){
     if(i.moving)return Output::Brake;
     if(now-since<(attempts>=3?CooldownMs:RetryMs))return Output::None;
     if(attempts>=3)attempts=0;
     Enter(State::Center,now);return Output::CenterServo;
   }
   if(state==State::Stop){
     if(i.moving)return Output::Brake;
     if(now-since<150)return Output::None;
     if(attempts>=3){forward_ms=0;Enter(State::Wait,now);return Output::CenterServo;}
     ++attempts;left=center=right=-1;scan_begin=now;Enter(State::LeftScan,now);return Output::LeftServo;
   }
   if(state==State::Think){
     if(i.moving)return Output::Brake;
     // Both flanks need room for the footprint to rotate; rear is unmeasured.
     if(center<=TurnClearCm || left<=TurnClearCm || right<=TurnClearCm ||
        (left<=i.avoid&&right<=i.avoid)){
       // One conservative escape only after a recent straight advance, never cross the 10cm gate.
       if(left>0&&center>StopCm&&right>0&&left<=i.avoid&&center<=i.avoid&&right<=i.avoid&&forward_ms>=600){
         reverse_ms=forward_ms/2; if(reverse_ms>2000)reverse_ms=2000;forward_ms=0;
         Enter(State::ReverseCenter,now);return Output::CenterServo;
       }
       forward_ms=0;Enter(State::Wait,now);return Output::CenterServo;}
     turn_left=left>=right;Enter(State::Recenter,now);return Output::CenterServo;
   }
   if(now-since>((state==State::Center||state==State::Verify||state==State::Recenter||state==State::ReverseCenter)?2500:ScanDeadline))return Recover(now);
   if(!New(i,now))return Output::None;
   if(state==State::LeftScan){left=Near(i);Enter(State::CenterScan,now);return Output::CenterServo;}
   if(state==State::CenterScan){center=Near(i);Enter(State::RightScan,now);return Output::RightServo;}
   if(state==State::RightScan){right=Near(i);Enter(State::Think,now);return Output::None;}
   if(state==State::ReverseCenter){
     if(!i.safe||Near(i)<=StopCm)return Output::None;
     if(now-scan_begin>6500||reverse_ms<=0)return Recover(now);
     Enter(State::Reverse,now);return Output::Reverse;
   }
   if(state==State::Recenter){
     if(now-scan_begin>6500)return Recover(now);
     if(Near(i)<=TurnClearCm)return Recover(now);
     if(!i.safe)return Output::None;
     forward_ms=0;Enter(State::Turn,now);return turn_left?Output::TurnLeft:Output::TurnRight;
   }
   if(state==State::Center||state==State::Verify){
     if(Near(i)<=i.avoid){Enter(State::Stop,now);return Output::Brake;}
     if(!i.safe)return Output::None;
     attempts=0;Enter(State::Forward,now);return Output::Forward;
   }
   return Recover(now);
 }
};
inline const char* Name(State s){
 switch(s){case State::Off:return "OFF";case State::Center:return "CENTER";
 case State::Forward:return "EXPLORE";case State::Stop:return "STOP";
 case State::LeftScan:return "SCAN_LEFT";case State::CenterScan:return "SCAN_CENTER";
 case State::RightScan:return "SCAN_RIGHT";case State::Think:return "THINK";
 case State::Recenter:return "RECENTER";case State::Turn:return "TURN";
 case State::Verify:return "VERIFY";case State::ReverseCenter:return "REVERSE_CHECK";case State::Reverse:return "REVERSE";case State::Recovery:return "RECOVERY";case State::Wait:return "WAIT";}
 return "UNKNOWN";
}
}
