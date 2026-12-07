#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
namespace teo_ota {
struct Transfer {
    size_t expected=0,received=0;bool failed=false;
    explicit Transfer(size_t size):expected(size){}
    bool Add(size_t count){if(failed||count==0||count>expected-received){failed=true;return false;}received+=count;return true;}
    bool Done(bool hash_matches,bool eof)const{return !failed&&received==expected&&hash_matches&&eof;}
};
struct Version {uint32_t a=0,b=0,c=0;std::string pre;bool valid=false;};
inline Version Parse(const std::string&s){Version v;size_t p=0;uint32_t*parts[]={&v.a,&v.b,&v.c};for(int i=0;i<3;i++){size_t start=p;uint64_t n=0;while(p<s.size()&&s[p]>='0'&&s[p]<='9'){n=n*10+s[p++]-'0';if(n>UINT32_MAX)return v;}if(p==start||(p-start>1&&s[start]=='0'))return v;*parts[i]=n;if(i<2){if(p>=s.size()||s[p++]!='.')return v;}}if(p<s.size()){if(s[p++]!='-'||p==s.size())return v;v.pre=s.substr(p);for(char ch:v.pre)if(!((ch>='0'&&ch<='9')||(ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||ch=='-'||ch=='.'))return v;if(v.pre.front()=='.'||v.pre.back()=='.'||v.pre.find("..")!=std::string::npos)return v;size_t start=0;while(start<v.pre.size()){size_t end=v.pre.find('.',start);if(end==std::string::npos)end=v.pre.size();auto id=v.pre.substr(start,end-start);if(id.size()>1&&id[0]=='0'&&id.find_first_not_of("0123456789")==std::string::npos)return v;start=end+1;}}v.valid=true;return v;}
inline int Cmp(const std::string&x,const std::string&y){auto a=Parse(x),b=Parse(y);if(!a.valid||!b.valid)return 0;for(auto n:{std::pair<uint32_t,uint32_t>{a.a,b.a},{a.b,b.b},{a.c,b.c}})if(n.first!=n.second)return n.first>n.second?1:-1;if(a.pre==b.pre)return 0;if(a.pre.empty())return 1;if(b.pre.empty())return -1;size_t i=0,j=0;while(i<a.pre.size()||j<b.pre.size()){if(i>=a.pre.size())return -1;if(j>=b.pre.size())return 1;auto ie=a.pre.find('.',i),je=b.pre.find('.',j);if(ie==std::string::npos)ie=a.pre.size();if(je==std::string::npos)je=b.pre.size();auto s=a.pre.substr(i,ie-i),t=b.pre.substr(j,je-j);bool sn=s.find_first_not_of("0123456789")==std::string::npos,tn=t.find_first_not_of("0123456789")==std::string::npos;if(s!=t){if(sn!=tn)return sn?-1:1;if(sn&&s.size()!=t.size())return s.size()>t.size()?1:-1;return s>t?1:-1;}i=ie+1;j=je+1;}return 0;}
inline bool Hex(const std::string&s){return s.size()==64&&s.find_first_not_of("0123456789abcdef")==std::string::npos;}
inline bool Https(const std::string&s){return s.rfind("https://",0)==0&&s.size()>8&&s.find_first_of("\r\n @#?",8)==std::string::npos;}
inline const std::vector<std::string>& Fields(){static const std::vector<std::string> f={"repository","release","version","channel","board","hardware","partition_sha256","assets_sha256","assets_size","size","sha256","url","deploy","flash_bytes","psram_bytes","project","min_bootloader"};return f;}
inline std::string Canonical(const std::map<std::string,std::string>&m){std::string out="teo-native-ota-v3";for(auto&key:Fields()){auto it=m.find(key);if(it==m.end()||it->second.empty()||it->second.find_first_of("|\r\n")!=std::string::npos)return "";out+='|';out+=it->second;}return out;}
inline bool Compatible(const std::map<std::string,std::string>&m,const std::string&current,const std::string&channel){auto get=[&](const char*k){auto i=m.find(k);return i==m.end()?std::string():i->second;};auto version=get("version");auto v=Parse(version);return !Canonical(m).empty()&&v.valid&&Cmp(version,current)>0&&(channel=="testing"||channel=="stable")&&get("channel")==channel&&(channel!="stable"||v.pre.empty())&&get("repository")=="anhdungphan007-ship-it/TEO-ROBOT"&&get("release")=="teo-xiaozhi-vn-v"+version&&get("board")=="esp32s3-n16r8"&&get("hardware")=="teo-vn-gpio-v1-6m-embedded"&&get("partition_sha256")=="e350bc219885248da335e74c9fed6ce36f5eb07f4e6bc8018f43591d38695f6f"&&get("assets_sha256")=="45e97ec886ceedde7666dd1c266f5417feef63083c7273852f02592253e84e2d"&&get("assets_size")=="322459"&&get("flash_bytes")=="16777216"&&get("psram_bytes")=="8388608"&&get("project")=="xiaozhi_vn"&&get("min_bootloader")=="native-v111-rollback"&&get("deploy")=="true"&&Hex(get("sha256"))&&Https(get("url"));}
}
