#pragma once
#include <string>
#include <cstddef>
#include <cstdint>
namespace TeoFull {
void Init();void RegisterTools();void Observe(const std::string& text);
void StateChanged(int state);bool Halted();bool MediaReady();bool MediaActive();
bool BlocksConversation();
bool PauseConversation();
void Request(const std::string& action,const std::string& value="");
void MediaFailure(const char* message) noexcept;
void DacWritten(size_t n);size_t DacCount();void MediaWritten(size_t n);
void PauseMedia(bool pause);bool MotionAllowed();const char *MotionBlock(int duty = 40);
const char *Interlock();
bool Aim(int deg);
int Angle();
struct Range {int cm; int64_t measured;};
Range ReadRange();
int ScanAngle(int index);std::string Status();
std::string FindMusic(const std::string& query,const std::string& artist);
}
