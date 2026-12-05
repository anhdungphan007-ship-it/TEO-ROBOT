#pragma once
#include "vietnamese_font.hpp"
#include <string>
#include <vector>
inline std::vector<uint32_t> vn_decode(const std::string&s){
 std::vector<uint32_t> out;
 for(size_t i=0;i<s.size()&&out.size()<3500;){
  unsigned char a=s[i++];uint32_t c=a;int n=0;
  if(a>=0xc2&&a<=0xdf){c=a&31;n=1;}else if(a>=0xe0&&a<=0xef){c=a&15;n=2;}else if(a>=0xf0&&a<=0xf4){c=a&7;n=3;}else if(a>=128)c='?';
  if(i+n>s.size()){out.push_back('?');break;}
  for(int j=0;j<n;j++){unsigned char b=s[i++];if((b&192)!=128){c='?';break;}c=(c<<6)|(b&63);}
  bool joined=false;
  if(!out.empty())for(auto&p:vn_compositions)if(p.base==out.back()&&p.mark==c){out.back()=p.result;joined=true;break;}
  if(!joined)out.push_back(c);
 }
 return out;
}
inline std::vector<std::vector<uint32_t>> vn_wrap(const std::string&s,size_t cols){
 std::vector<std::vector<uint32_t>> lines(1);size_t space=std::string::npos;
 for(auto c:vn_decode(s)){
  if(c=='\r')continue;
  if(c=='\n'){lines.emplace_back();space=std::string::npos;continue;}
  if(lines.back().size()>=cols){
   std::vector<uint32_t> tail;
   if(space!=std::string::npos){tail.assign(lines.back().begin()+space+1,lines.back().end());lines.back().resize(space);}
   lines.push_back(tail);space=std::string::npos;
  }
  if(c==' '){if(lines.back().empty())continue;space=lines.back().size();}
  lines.back().push_back(c);
 }
 return lines;
}
