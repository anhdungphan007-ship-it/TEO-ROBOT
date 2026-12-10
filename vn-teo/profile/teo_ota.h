#pragma once
#include <string>
namespace TeoOta {
void ObserveStt(const std::string& text);
std::string Screen();
void Init();void RegisterTools();bool Busy();
bool BlocksConversation();std::string Status();
void RequestCheck();void RequestInstall();
}
