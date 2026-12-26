#pragma once
#include <cstdint>
namespace teo_auto {
constexpr int AvoidCm=30, Duty=40, TurnMs=400, PulseMs=250;
constexpr int64_t ScanDeadline=1800, SettleMs=250;
enum class State { Off, Center, Forward, LeftScan, RightScan, Recenter, Turn, Verify, Blocked };
enum class Output { None, Brake, Forward, LeftServo, RightServo, CenterServo, TurnLeft, TurnRight, Abort };
struct Input { bool enabled, safe, fresh, moving; int cm, raw; int64_t stamp; };
struct Navigator {
 State state=State::Off;
 int left=-1,right=-1;
 int64_t since=0;
 bool turn_left=false;
 unsigned attempts=0;
 void Enter(State s,int64_t now){state=s;since=now;}
 Output Abort(int64_t now){Enter(State::Blocked,now);return Output::Abort;}
 bool New(const Input& i,int64_t now)const{
   return i.fresh && i.stamp>=since+SettleMs && i.stamp<=now && now-i.stamp<=350 &&
          i.cm>=2 && i.cm<=400 && i.raw>=2 && i.raw<=400;
 }
 Output Tick(int64_t now,const Input& i){
   if(!i.enabled){Enter(State::Off,now);return Output::None;}
   if(state==State::Blocked && now-since<1000)return Output::None;
   if(state==State::Off||state==State::Blocked){left=right=-1;attempts=0;Enter(State::Center,now);return Output::CenterServo;}
   if(now<since)return Abort(now);
   if(state==State::Forward){
     if(!i.fresh)return Abort(now);
     if(i.cm<=AvoidCm||i.raw<=AvoidCm){Enter(State::LeftScan,now);return Output::LeftServo;}
     if(!i.safe)return Abort(now);
     return Output::Forward;
   }
   if(state==State::Turn){
     if(!i.fresh||!i.safe)return Abort(now);
     if(i.moving)return Output::None;
     if(now-since<TurnMs)return Abort(now);
     Enter(State::Verify,now);return Output::CenterServo;
   }
   if(now-since>ScanDeadline)return Abort(now);
   if(!New(i,now))return Output::None;
   if(state==State::LeftScan){
     left=i.cm<i.raw?i.cm:i.raw;Enter(State::RightScan,now);return Output::RightServo;
   }
   if(state==State::RightScan){
     right=i.cm<i.raw?i.cm:i.raw;
     if((left<=AvoidCm&&right<=AvoidCm)||++attempts>3)return Abort(now);
     turn_left=left>=right;Enter(State::Recenter,now);return Output::CenterServo;
   }
   if(state==State::Recenter){
     if(!i.safe)return Output::None;
     Enter(State::Turn,now);return turn_left?Output::TurnLeft:Output::TurnRight;
   }
   if(state==State::Center||state==State::Verify){
     if(i.cm<=AvoidCm||i.raw<=AvoidCm){Enter(State::LeftScan,now);return Output::LeftServo;}
     if(!i.safe)return Output::None;
     attempts=0;Enter(State::Forward,now);return Output::Forward;
   }
   return Abort(now);
 }
};
inline const char* Name(State s){
 switch(s){case State::Off:return "OFF";case State::Center:return "CENTER";
 case State::Forward:return "FORWARD";case State::LeftScan:return "SCAN_LEFT";
 case State::RightScan:return "SCAN_RIGHT";case State::Recenter:return "RECENTER";
 case State::Turn:return "TURN";case State::Verify:return "VERIFY";case State::Blocked:return "BLOCKED";}
 return "UNKNOWN";
}
}
