#pragma once
#include <string>
#include <functional>
bool secure_json(const std::string&url,std::string&body,int&status,size_t limit=65536,const std::string&post="",const std::string&headers="");
bool secure_binary(const std::string&url,unsigned char*data,size_t size,std::function<void(size_t)> progress,const std::string&headers="");
