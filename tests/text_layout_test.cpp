#include "text_layout.hpp"
#include <cassert>
#include <iostream>
int main(){
 auto a=vn_decode("Tèo ơi, bạn khỏe không?");assert(a.size()==23);
 auto b=vn_decode("e\xcc\x80");assert(b.size()==1&&b[0]==0xe8);
 for(auto s:{"Tèo trả lời tiếng Việt có dấu. Đây là câu rất dài để kiểm tra phân trang.","abcdefghijklmnopqrstuvwxyzz","abc\ndef"}){
  auto lines=vn_wrap(s,12);for(auto&line:lines)assert(line.size()<=12);
 }
 assert(!vn_decode(std::string("\xe1",1)).empty());
 std::cout<<"PASS Vietnamese UTF8 NFC/NFD glyph composition, wrap and truncated input\n";
}
