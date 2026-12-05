#pragma once
struct VoiceVad {
 int count=0,silence=0,voiced=0;
 void reset(){count=silence=voiced=0;}
 // Bounded 5-second utterance, at least 300ms voice, silence endpoint800ms.
 int feed(int samples,int rms,bool blocked){
  if(blocked){reset();return 0;}
  if(!count&&rms<180)return 0;
  count+=samples;
  if(rms>=180){silence=0;voiced+=samples;}else silence+=samples;
  if(count>=80000||silence>=12800)return voiced>=4800?1:-1;
  return 0;
 }
};
