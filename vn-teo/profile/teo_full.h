#pragma once
#include <string>
#include <cstddef>
namespace TeoFull {
void Init();void RegisterTools();void Observe(const std::string&);
void StateChanged(int state);bool Halted();bool BlocksConversation();void AiOnline(bool);
bool FrontNear(int cm=30); bool StartAutonomous(); int Distance(); int ServoAngle();
bool MotionAllowed();const char* MotionBlock();std::string Status();
void AudioFailure(const char*) noexcept;void DacWritten(size_t);size_t DacCount();
bool TakeReadyNotice();std::string GreetingText();
}
