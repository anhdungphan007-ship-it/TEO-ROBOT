#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include "teo_motor_policy.h"
namespace teo_audio {
inline int TestRequest(const std::string& raw){
 auto s=teo::Normalize(raw);
 for(auto phrase:{"kiểm tra mic","kiểm tra micro","kiểm tra microphone","thu wav","bắt đầu thu wav","thu âm kiểm tra"})if(s==phrase)return 1;
 for(auto phrase:{"kiểm tra loa","kiểm tra dac","test loa","kiểm tra loa 440hz","kiểm tra loa 1000hz","phát tone 440hz","phát tone 1000hz"})if(s==phrase)return 2;
 return 0;
}

inline int16_t Pcm32(int32_t raw,int gain100=100){
    // INMP441 signed 24-bit data is MSB aligned in a 32-bit Philips slot.
    const int64_t value=static_cast<int64_t>(raw>>16)*std::clamp(gain100,25,800)/100;
    return static_cast<int16_t>(std::clamp<int64_t>(value,-32768,32767));
}
inline int32_t Dac(int16_t sample,int volume){
    const int64_t v=std::clamp(volume,0,100);
    return static_cast<int32_t>(static_cast<int64_t>(sample)*65536*v*v/10000);
}
struct Meter {
    uint64_t count=0,clipped=0;double square=0;int peak=0;
    void Add(int16_t x){int a=std::abs(static_cast<int>(x));count++;square+=double(x)*x;peak=std::max(peak,a);if(a>=32760)clipped++;}
    double Rms()const{return count?std::sqrt(square/count):0;}
    double Clip()const{return count?100.0*clipped/count:0;}
};
inline void WavHeader(uint8_t* b,uint32_t samples){
    auto u32=[&](int o,uint32_t v){for(int k=0;k<4;k++)b[o+k]=(v>>(8*k))&255;};
    auto u16=[&](int o,uint16_t v){b[o]=v&255;b[o+1]=v>>8;};
    std::memcpy(b,"RIFF",4);u32(4,36+samples*2);std::memcpy(b+8,"WAVEfmt ",8);u32(16,16);u16(20,1);u16(22,1);u32(24,16000);u32(28,32000);u16(32,2);u16(34,16);std::memcpy(b+36,"data",4);u32(40,samples*2);
}
}
