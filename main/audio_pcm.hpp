#pragma once
#include <algorithm>
#include <cstdint>
#include <cmath>
struct PcmStats{int peak=0,left=0,right=0,zeros=0,clips=0;double sum=0;};
inline PcmStats pcm_convert(const int32_t*raw,int count,int channel,int gain,double&dc,int16_t*out){PcmStats s;for(int i=0;i<count;i++){s.left=std::max(s.left,std::abs(int(raw[i*2]>>16)));s.right=std::max(s.right,std::abs(int(raw[i*2+1]>>16)));int v=raw[i*2+channel]>>16;if(!v)s.zeros++;dc+=.001*(v-dc);int amplified=int((v-dc)*gain);if(amplified>32767||amplified< -32768)s.clips++;int sample=std::clamp(amplified,-32768,32767);out[i]=sample;s.peak=std::max(s.peak,std::abs(sample));s.sum+=double(sample)*sample;}return s;}
