#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace teo_http {
constexpr size_t MaxUrl=6144,MaxHeaders=16384,MaxBody=8192,RxBytes=1024;
constexpr int64_t BootGraceUs=90000000,PeriodUs=1800000000LL;
inline size_t TxBytes(const char* url){size_t n=url?strnlen(url,MaxUrl+1):0;return n&&n<=MaxUrl?(n+64<1024?1024:n+64):0;}
inline int64_t BackoffUs(unsigned failures){unsigned n=failures>6?6:failures;int64_t delay=30000000LL<<n;return delay>PeriodUs?PeriodUs:delay;}
constexpr size_t MinInternal = 65536, MinLargest = 16384, MinPsram = 131072;
inline bool Resources(size_t free_internal,size_t largest_internal,size_t free_psram){return free_internal>=MinInternal&&largest_internal>=MinLargest&&free_psram>=MinPsram;}
inline bool Slots(uint32_t left,uint32_t right,uint32_t left_size,uint32_t right_size){return left==0x20000&&right==0x620000&&left_size==right_size&&(left_size==0x400000||left_size==0x600000)&&left+left_size<=right&&right+right_size<=0xc20000;}
struct Bounds {size_t headers=0,body=0;bool failed=false;
 bool Header(size_t key,size_t value){if(failed||key>MaxHeaders||value>MaxHeaders||key+value>MaxHeaders-headers){failed=true;return false;}headers+=key+value;return true;}
 bool Body(size_t n){if(failed||n>MaxBody-body){failed=true;return false;}body+=n;return true;}
};
}
