#pragma once
#include <string>
#include <vector>
#include <cctype>
namespace teo_ota {
struct Version{int major=0,minor=0,patch=0;std::vector<std::string> pre;bool valid=false;};
inline bool digits(const std::string&s){if(s.empty())return false;for(char c:s)if(c<'0'||c>'9')return false;return true;}
inline Version parse(std::string s){Version v;if(s.size()>63)return v;if(s.size()&&s[0]=='v')s.erase(0,1);auto dash=s.find('-');std::string core=s.substr(0,dash);std::vector<int> nums;size_t begin=0;for(size_t i=0;i<=core.size();i++)if(i==core.size()||core[i]=='.'){auto n=core.substr(begin,i-begin);if(!digits(n)||n.size()>6||(n.size()>1&&n[0]=='0'))return v;nums.push_back(std::stoi(n));begin=i+1;}if(nums.size()!=3)return v;v.major=nums[0];v.minor=nums[1];v.patch=nums[2];if(dash!=std::string::npos){std::string pre=s.substr(dash+1);begin=0;for(size_t i=0;i<=pre.size();i++)if(i==pre.size()||pre[i]=='.'){auto n=pre.substr(begin,i-begin);if(n.empty()||(digits(n)&&n.size()>1&&n[0]=='0'))return v;for(char c:n)if(!std::isalnum((unsigned char)c)&&c!='-')return v;v.pre.push_back(n);begin=i+1;}}v.valid=true;return v;}
inline int compare(const Version&a,const Version&b){for(int d:{a.major-b.major,a.minor-b.minor,a.patch-b.patch})if(d)return d>0?1:-1;if(a.pre.empty()!=b.pre.empty())return a.pre.empty()?1:-1;for(size_t i=0;i<a.pre.size()&&i<b.pre.size();i++){auto&x=a.pre[i];auto&y=b.pre[i];if(x==y)continue;bool xn=digits(x),yn=digits(y);if(xn!=yn)return xn?-1:1;if(xn&&x.size()!=y.size())return x.size()>y.size()?1:-1;return x>y?1:-1;}return a.pre.size()==b.pre.size()?0:a.pre.size()>b.pre.size()?1:-1;}
inline bool newer(const std::string&a,const std::string&b){auto x=parse(a),y=parse(b);return x.valid&&y.valid&&compare(x,y)>0;}
inline bool https(const std::string&s){return s.rfind("https://",0)==0&&s.size()<4096&&s.find_first_of("\r\n|@# ")==std::string::npos;}
inline bool field(const std::string&s){return !s.empty()&&s.find_first_of("|\r\n")==std::string::npos;}
constexpr const char* release="0.4.0-test.3";
constexpr const char* image="0.4.0.3";
constexpr const char* repository="anhdungphan007-ship-it/TEO-ROBOT";
constexpr const char* hardware="4wd-st7735-inmp441-v1";
constexpr const char* partitions="a5754310114dcb0c2b46c3a988498d2cb45aca117161b5a1c6660289ec0fbc81";
}
