#pragma once
#include <string_view>
#include <cstring>
#include <cstdint>
#include <charconv>
namespace teo_web {
enum class Action { Invalid, Status, Press, Renew, Release, Stop, Emergency, Auto, Manual, Speed };
struct Command { Action action=Action::Invalid; int value=0; uint32_t seq=0; };
inline Command Parse(std::string_view s){
 if(s=="status")return {Action::Status};
 // Monotonic sequence blocks delayed press/hold after release.
 auto split=s.rfind(' ');
 if(split!=std::string_view::npos) {
  uint32_t seq=0;auto first=s.data()+split+1;auto end=s.data()+s.size();
  auto r=std::from_chars(first,end,seq);
  if(r.ec==std::errc{}&&r.ptr==end&&seq) {
   auto prefix=s.substr(0,split);
   if(prefix=="stop")return {Action::Stop,0,seq};
   if(prefix=="emergency")return {Action::Emergency,0,seq};
   if(prefix=="manual")return {Action::Manual,0,seq};
   if(prefix=="auto")return {Action::Auto,0,seq};
   if(prefix=="hold")return {Action::Renew,0,seq};
   if(prefix=="release")return {Action::Release,0,seq};
   if(prefix.size()==7&&prefix.substr(0,6)=="press "&&prefix[6]>='0'&&prefix[6]<='3')return {Action::Press,prefix[6]-'0',seq};
  }
 }


 if(s.size()>=7&&s.size()<=9&&s.substr(0,6)=="speed "){
  int n=0;for(char c:s.substr(6)){if(c<'0'||c>'9')return {};n=n*10+c-'0';}
  if(n>=1&&n<=100)return {Action::Speed,n};
 }
 return {};
}
struct LeaseOrder {
 uint32_t sequence=0;bool pressed=false;
 bool Press(uint32_t n){if(n<=sequence)return false;sequence=n;pressed=true;return true;}
 bool Hold(uint32_t n)const{return pressed&&n==sequence;}
 void Release(uint32_t n){if(n>=sequence){sequence=n;pressed=false;}}
 void Stop(){pressed=false;}
};
struct Pairing {
 char pin[9]={},client[33]={};
 unsigned failed=0;
 void Reset(const char* value){std::memcpy(pin,value,9);client[0]=0;failed=0;}
 bool Authorize(std::string_view code,std::string_view id){
   if(id.size()!=32)return false;
   for(char c:id)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;
   if(client[0])return code==pin&&id==client;
   if(failed>=5)return false;
   if(code!=pin){++failed;return false;}
   std::memcpy(client,id.data(),32);client[32]=0;return true;
 }
};
}
