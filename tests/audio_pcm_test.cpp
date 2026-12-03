#include "audio_pcm.hpp"
#include <cassert>
int main(){int32_t raw[8]={1000*65536,-2000*65536,1000*65536,-2000*65536,0,0,0,0};int16_t out[4];double dc=0;auto l=pcm_convert(raw,4,0,1,dc,out);assert(l.left==1000&&l.right==2000&&l.zeros==2&&l.clips==0);assert(out[0]>=998&&out[0]<=1000);dc=0;auto r=pcm_convert(raw,4,1,1,dc,out);assert(out[0]<-1990&&r.peak>1990);dc=0;auto clip=pcm_convert(raw,4,1,32,dc,out);assert(clip.clips==2&&out[0]==-32768);int32_t silence[8]={};dc=0;auto z=pcm_convert(silence,4,0,8,dc,out);assert(z.zeros==4&&z.peak==0&&z.sum==0);}
