#include "../profile/teo_audio_policy.h"
#include "../profile/teo_ota_policy.h"
#include <cassert>
#include <climits>
#include <iostream>
int main(){
 using namespace teo_audio;
 assert(TestRequest("Kiểm tra micro.")==1);assert(TestRequest("thu WAV")==1);assert(TestRequest("kiểm tra loa")==2);for(auto text:{"đừng thu wav","thu wav được không?","hãy nói thu wav","\"thu wav\""})assert(TestRequest(text)==0);
 assert(Pcm32(0x10000000)==4096);assert(Pcm32(INT32_MAX)==32767);assert(Pcm32(INT32_MIN)==-32768);assert(Pcm32(INT32_MAX,800)==32767);assert(Pcm32(INT32_MIN,800)==-32768);assert(Pcm32(0)==0);
 assert(Dac(32767,100)==2147418112);assert(Dac(-32768,100)==INT32_MIN);assert(Dac(1000,0)==0);assert(Dac(1000,50)==1000*16384);
 Meter meter;for(int i=0;i<100;i++)meter.Add(i%2?1000:-1000);assert(meter.Rms()==1000&&meter.peak==1000&&meter.Clip()==0);meter.Add(INT16_MIN);assert(meter.clipped==1);
 uint8_t header[44]={};WavHeader(header,80000);assert(!memcmp(header,"RIFF",4)&&!memcmp(header+8,"WAVE",4));assert(header[22]==1&&header[34]==16&&header[24]==0x80&&header[25]==0x3e);
 using namespace teo_ota;
 for(auto s:{"1.1.1","1.10.0","2.0.0-alpha.10","2.0.0-alpha.2","1.1.1-rc.1"})assert(Parse(s).valid);
 for(auto s:{"v1.1.1","1.01.1","1.1","1.1.1-","1.1.1-01","1.1.1-a..b","4294967296.1.1","1.1.1+build"})assert(!Parse(s).valid);
 assert(Cmp("1.10.0","1.9.9")>0);assert(Cmp("1.1.1","1.1.0")>0);assert(Cmp("1.1.1","1.1.1")==0);assert(Cmp("1.1.0","1.1.1")<0);assert(Cmp("2.0.0-alpha.10","2.0.0-alpha.2")>0);assert(Cmp("2.0.0","2.0.0-rc.1")>0);assert(Cmp("2.0.0-1","2.0.0-a")<0);
 std::map<std::string,std::string> m={{"repository","anhdungphan007-ship-it/TEO-ROBOT"},{"release","teo-xiaozhi-vn-v1.1.2"},{"version","1.1.2"},{"channel","testing"},{"board","esp32s3-n16r8"},{"hardware","teo-vn-gpio-v1-6m-embedded"},{"partition_sha256","e350bc219885248da335e74c9fed6ce36f5eb07f4e6bc8018f43591d38695f6f"},{"assets_sha256","45e97ec886ceedde7666dd1c266f5417feef63083c7273852f02592253e84e2d"},{"assets_size","322459"},{"size","3334848"},{"sha256",std::string(64,'a')},{"url","https://github.com/anhdungphan007-ship-it/TEO-ROBOT/releases/download/teo-xiaozhi-vn-v1.1.2/teo-xiaozhi-vn-1.1.2-app.bin"},{"deploy","true"},{"flash_bytes","16777216"},{"psram_bytes","8388608"},{"project","xiaozhi_vn"},{"min_bootloader","native-v111-rollback"}};
 assert(Compatible(m,"1.1.1","testing"));assert(!Compatible(m,"1.1.2","testing"));assert(!Compatible(m,"1.2.0","testing"));assert(!Compatible(m,"1.1.1","stable"));
 for(auto field:{"board","hardware","partition_sha256","assets_sha256","assets_size","project","min_bootloader","deploy","flash_bytes","psram_bytes"}){auto bad=m;bad[field]="wrong";assert(!Compatible(bad,"1.1.1","testing"));}
 auto bad=m;bad["url"]="http://insecure.example/bin";assert(!Compatible(bad,"1.1.1","testing"));
 Transfer complete(100);assert(complete.Add(50)&&complete.Add(50));assert(complete.Done(true,true));assert(!complete.Done(false,true));assert(!complete.Done(true,false));
 Transfer interrupted(100);assert(interrupted.Add(50));assert(!interrupted.Done(true,true));assert(!interrupted.Add(0));assert(!interrupted.Done(true,true));
 Transfer oversized(100);assert(!oversized.Add(101));assert(!oversized.Done(true,true));
 std::cout<<"CANONICAL:"<<Canonical(m)<<"\n";
 std::cout<<"PASS audio conversion/gain/saturation/stereo scaling/WAV/metrics; semver, compatibility, size/hash/EOF transaction gates\n";
}
