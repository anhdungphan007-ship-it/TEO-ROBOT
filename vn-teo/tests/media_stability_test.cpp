#include "../profile/teo_media_policy.h"
#include "../profile/teo_motor_policy.h"
#include <vector>
#include <cassert>
#include <cstring>
#include <future>
#include <condition_variable>
#include <mutex>
#include <chrono>
#include <iostream>
int main(){
 // Actual feeder capacity and boundary arithmetic: chunks formerly overwrote a4096-byte allocation.
 std::vector<uint8_t> target(teo_media::RadioCapacity+16,0xa5),chunk(2048,0x5a);size_t used=4000;
 assert(teo_media::AppendFits(used,chunk.size()));memcpy(target.data()+used,chunk.data(),chunk.size());for(size_t i=teo_media::RadioCapacity;i<target.size();i++)assert(target[i]==0xa5);
 for(size_t n:{0u,1u,4096u,8192u,8193u})for(size_t m:{0u,1u,2048u,8192u})assert(teo_media::AppendFits(n,m)==(n<=8192&&m<=8192-n));
 assert(!teo_media::DecoderProgress(2048,0));assert(!teo_media::DecoderProgress(2048,-1));assert(!teo_media::DecoderProgress(2048,2049));assert(teo_media::DecoderProgress(2048,1024));
 assert(!teo_media::OutputGrowth(8192,8192));assert(!teo_media::OutputGrowth(8192,1000000));assert(teo_media::OutputGrowth(8192,16384));
 int16_t silence[16]={};assert(teo_media::Envelope(silence,16)==0);int16_t pcm[16];for(auto& p:pcm)p=9000;assert(teo_media::Envelope(pcm,16)==100);
 for(auto text:{"nhích tới","nhích lên","nhích tới một chút"})assert(teo::Parse(text).action==teo::Action::Forward);
 assert(teo::Parse("lùi một chút").action==teo::Action::Backward);assert(teo::Parse("chạy chậm").action==teo::Action::Slower);
 for(auto text:{"đừng nhích tới","nhích tới được không?","tôi nói lùi một chút","nếu chạy chậm"})assert(teo::Parse(text).action==teo::Action::None);
 // A HTTP failure before the first packet must wake the actual production priming predicate.
 std::mutex mu;std::condition_variable cv;bool playing=true,downloading=true;
 auto worker=std::async(std::launch::async,[&](){std::unique_lock<std::mutex> l(mu);return cv.wait_for(l,std::chrono::seconds(1),[&](){return teo_media::Ready(playing,downloading,0,8192);});});
 {std::lock_guard<std::mutex> l(mu);downloading=false;}cv.notify_all();assert(worker.get());
 assert(teo_media::Ready(false,true,0,8192));assert(!teo_media::Ready(true,true,0,8192));
 std::cout<<"PASS radio capacity/canary/bounds, zero progress/oversize decode, real PCM envelope, safe natural motor grammar\n";
}
