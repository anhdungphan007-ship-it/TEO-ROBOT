#include "voice_vad.hpp"
#include <cassert>
int main(){VoiceVad v;assert(v.feed(256,0,false)==0&&v.count==0);
 for(int i=0;i<20;i++)assert(v.feed(256,300,false)==0);
 for(int i=0;i<49;i++)assert(v.feed(256,0,false)==0);
 assert(v.feed(256,0,false)==1);
 assert(v.feed(256,300,true)==0&&v.count==0);
 assert(v.feed(256,300,false)==0);assert(v.feed(12800,0,false)==-1);
 v.reset();for(int i=0;i<312;i++)assert(v.feed(256,300,false)==0);assert(v.feed(128,300,false)==1);
}
