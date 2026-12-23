#pragma once
#include <string>
#include <cstddef>
namespace TeoFull {
void Init();void RegisterTools();void Observe(const std::string&);
void StateChanged(int state);bool Halted();bool BlocksConversation();void AiOnline(bool);
bool FrontNear(int threshold=30);
bool StartAutoLocal();int Distance();
bool HardMotionBlock();
bool MotionAllowed();const char* MotionBlock();std::string Status();
void AudioFailure(const char*) noexcept;void DacWritten(size_t);size_t DacCount();

}
