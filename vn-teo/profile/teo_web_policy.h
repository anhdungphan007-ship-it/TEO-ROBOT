#pragma once
#include <string_view>
#include <cstring>
#include "teo_auto_policy.h"
namespace teo_web {
enum class Action { Invalid, Status, Press, Renew, Release, Stop, Emergency, Auto, Manual, Speed };
struct Command { Action action=Action::Invalid; int value=0; };
inline Command Parse(std::string_view s){
 if(s=="status")return {Action::Status};
 if(s=="hold")return {Action::Renew};
 if(s=="release")return {Action::Release};
 if(s=="stop")return {Action::Stop};
 if(s=="emergency")return {Action::Emergency};
 if(s=="auto")return {Action::Auto};
 if(s=="manual")return {Action::Manual};
 if(s.size()==7&&s.substr(0,6)=="press "&&s[6]>='0'&&s[6]<='3')return {Action::Press,s[6]-'0'};
 if(s.size()>=8&&s.size()<=9&&s.substr(0,6)=="speed "){
  int n=0;for(char c:s.substr(6)){if(c<'0'||c>'9')return {};n=n*10+c-'0';}
  if(teo_auto::SpeedValid(n))return {Action::Speed,n};
 }
 return {};
}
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
