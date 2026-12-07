#include "../profile/teo_full_policy.h"
#include "../profile/teo_stream_policy.h"
#include <vector>
#include <cassert>
#include <iostream>
int main(){
 static_assert(teo_full::PinUnique());teo_full::Button b;
 assert(!b.Tick(true,100));assert(!b.Tick(false,110));assert(!b.Tick(true,120));assert(!b.Tick(true,151));assert(!b.Tick(false,200));assert(b.Tick(false,231)==1);
 assert(!b.Tick(true,300));assert(!b.Tick(true,331));assert(b.Tick(true,2331)==2);assert(!b.Tick(true,2500));assert(!b.Tick(false,2600));assert(!b.Tick(false,2631));
 assert(teo_full::ServoDuty(-50)==teo_full::ServoDuty(30));assert(teo_full::ServoDuty(200)==teo_full::ServoDuty(150));assert(teo_full::ServoDuty(30)<teo_full::ServoDuty(90));
 assert(!teo_full::SafeRange(-1,0,true));assert(!teo_full::SafeRange(24,0,true));assert(!teo_full::SafeRange(30,351,true));assert(teo_full::SafeRange(25,350,true));assert(teo_full::SafeRange(-1,500,false));
 // Real TS demux: fragmented input, audio PES length excludes packet padding.
 std::vector<uint8_t> packet(188,0xff);packet[0]=0x47;packet[1]=0x41;packet[2]=0;packet[3]=0x10;
 uint8_t pes[]={0,0,1,0xc0,0,8,0x80,0,0,0xff,0xf1,1,2,3};std::copy(pes,pes+sizeof(pes),packet.begin()+4);
 teo_stream::TsAac ts;std::vector<uint8_t> out;auto sink=[&](const uint8_t* p,size_t n){out.insert(out.end(),p,p+n);return true;};
 assert(ts.Feed(packet.data(),43,sink));assert(out.empty());assert(ts.Feed(packet.data()+43,145,sink));assert((out==std::vector<uint8_t>{0xff,0xf1,1,2,3}));
 packet[1]=0x42;packet[7]=0xe0;out.clear();assert(ts.Feed(packet.data(),188,sink));assert(out.empty()); // video ignored
 packet[1]=0x41;packet[7]=0xc0;packet[3]=0x30;packet[4]=250;assert(ts.Feed(packet.data(),188,sink));assert(out.empty()); // malformed adaptation
 packet[3]=0x10;std::copy(pes,pes+sizeof(pes),packet.begin()+4);assert(!ts.Feed(packet.data(),188,[](const uint8_t*,size_t){return false;}));
 teo_stream::Id3Aac id3;uint8_t tag[]={73,68,51,4,0,0,0,0,0,2,7,8,255,241,9};out.clear();assert(id3.Feed(tag,5,sink));assert(id3.Feed(tag+5,10,sink));assert((out==std::vector<uint8_t>{255,241,9}));
 std::cout<<"PASS button bounce/short/hold, servo limits, range timeout/fail closed, actual fragmented TS AAC demux and sink cancellation\n";
}
