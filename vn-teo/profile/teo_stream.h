#pragma once
#include <string>
#include <functional>
#include <cstdint>
namespace TeoStream {std::string Text(const std::string& url,size_t limit=65536);bool Bytes(const std::string& url,const std::function<bool(const uint8_t*,size_t)>& sink,const std::function<bool()>& active);bool Hls(const std::string& url,const std::function<bool(const uint8_t*,size_t)>& sink,const std::function<bool()>& active);}
