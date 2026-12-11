#pragma once
#include <string>
#include <cstddef>
namespace TeoFull {
void Init();void RegisterTools();void Observe(const std::string& text);
void StateChanged(int state);bool Halted();bool MediaReady();bool MediaActive();
bool BlocksConversation();
bool PauseConversation();
void Request(const std::string& action,const std::string& value="");
void MediaFailure(const char* message) noexcept;
void DacWritten(size_t n);size_t DacCount();void MediaWritten(size_t n);
void PauseMedia(bool pause);bool MotionAllowed();const char *MotionBlock();std::string Status();
std::string FindMusic(const std::string& query,const std::string& artist);
}
