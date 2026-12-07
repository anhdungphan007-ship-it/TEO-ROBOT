#include "../profile/teo_public_policy.h"
#include "../profile/teo_ota_policy.h"
#include <cassert>
#include <iostream>
int main(){using namespace teo_public;
assert(AllowedUrl("https://github.com/anhdungphan007-ship-it/TEO-ROBOT"));
assert(AllowedUrl("https://release-assets.githubusercontent.com/a?sig=abc"));
for(auto u:{"http://github.com/a","https://github.com.evil/a","https://github.com@evil/a","https://evil/a","https://github.com/a\r\nHeader:x"})assert(!AllowedUrl(u));
assert(CheckVoice("kiểm tra bản cập nhật"));assert(!CheckVoice("đừng kiểm tra bản cập nhật"));
assert(!PowerReady(false,false,false));assert(PowerReady(false,true,false));assert(!PowerReady(false,true,true));
assert(ReleaseAllowed(false,false,"teo-xiaozhi-vn-v1.1.2","1.1.2"));assert(!ReleaseAllowed(false,true,"teo-xiaozhi-vn-v1.1.2","1.1.2"));assert(!ReleaseAllowed(true,false,"teo-xiaozhi-vn-v1.1.2","1.1.2"));
assert(!ReleaseAllowed(false,false,"v1.1.2","1.1.2"));
Jitter j;assert(!j.Ready(60,false,1000));assert(!j.Ready(300,false,1200));assert(j.Ready(360,false,1250));j.Starved();assert(j.underruns==1);assert(!j.Ready(60,false,2000));assert(j.Ready(60,false,2500));j.Reset();assert(j.Ready(60,true,3000));j.Reset();assert(!j.Ready(0,true,4000));
teo_ota::Transfer good(100);assert(good.Add(50));assert(good.Add(50));assert(good.Done(true,true));assert(!good.Done(false,true));assert(!good.Done(true,false));teo_ota::Transfer lost(100);assert(lost.Add(40));assert(!lost.Done(true,true));assert(!lost.Add(61));
assert(teo_ota::Cmp("1.1.2","1.1.2")==0);assert(teo_ota::Cmp("1.1.1","1.1.2")<0);assert(teo_ota::Cmp("1.10.0","1.9.0")>0);
std::cout<<"PASS Stable release/HTTPS host/voice/power/version/transfer/jitter360ms+500ms fallback tests\n";
}
