#include "../profile/teo_web_policy.h"
#include <string>
#include <cassert>
using namespace teo_web;
int main(){
 Pairing p;const char* a="0123456789abcdef0123456789abcdef";const char* b="ffffffffffffffffffffffffffffffff";
 p.Reset("12345678");
 assert(!p.Authorize("12345678","bad"));assert(!p.Authorize("00000000",a));
 assert(p.Authorize("12345678",a));assert(!p.Authorize("12345678",b));assert(!p.Authorize("00000000",a));
 p.Reset("87654321");for(int i=0;i<5;i++)assert(!p.Authorize("00000000",a));assert(!p.Authorize("87654321",a));
 for(int i=40;i<=100;i+=5){auto c=Parse("speed "+std::to_string(i));assert(c.action==Action::Speed&&c.value==i);}
 for(auto s:{"speed 0","speed 105","speed 49","press 4","press 0\n","stop now","hold extra",""})assert(Parse(s).action==Action::Invalid);
 assert(Parse("press 0").action==Action::Press);assert(Parse("hold").action==Action::Renew);assert(Parse("release").action==Action::Release);assert(Parse("emergency").action==Action::Emergency);
}
