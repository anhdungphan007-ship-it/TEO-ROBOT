#pragma once
#include <string>
#include "teo_motor_policy.h"
namespace teo_public {
inline bool AllowedUrl(const std::string& u){
 for(auto host:{"https://api.github.com/","https://github.com/","https://release-assets.githubusercontent.com/","https://objects.githubusercontent.com/"}) if(u.rfind(host,0)==0&&u.find_first_of("\r\n ")==std::string::npos)return true;
 return false;
}
inline bool CheckVoice(const std::string& s){auto n=teo::Normalize(s);return n=="kiểm tra bản cập nhật"||n=="kiểm tra cập nhật"||n=="cập nhật phần mềm"||n=="update software"||n=="check for updates";}
inline bool PowerReady(bool sensed,bool ups_attested,bool brownout){return !brownout&&(sensed||ups_attested);}
inline bool ReleaseAllowed(bool draft,bool prerelease,const std::string& tag,const std::string& version){return !draft&&!prerelease&&tag=="teo-xiaozhi-vn-v"+version;}
struct Jitter {
 static constexpr int target_ms=360,maximum_wait_ms=500;
 bool priming=true;long long started=0;unsigned underruns=0;
 void Reset(){priming=true;started=0;}
 bool Ready(int queued_ms,bool end,long long now){
  if(!priming)return queued_ms>0;
  if(!queued_ms)return false;
  if(!started)started=now;
  if(queued_ms>=target_ms||end||now-started>=maximum_wait_ms){priming=false;started=0;return true;}
  return false;
 }
 void Starved(){if(!priming){underruns++;priming=true;started=0;}}
};
}
