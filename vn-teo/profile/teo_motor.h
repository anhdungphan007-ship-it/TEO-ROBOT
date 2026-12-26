#pragma once
#include <cstdint>
#include <string>
#include <string_view>
namespace TeoMotor {
void Init();
bool Idle();
bool Moving();
bool ReadyForCommand();
bool BeginMaintenance(int owner);
void EndMaintenance(int owner);
void RegisterTools();
void Session(bool open);
void Stop();
bool AutoEnable();
bool AutoEnabled();
uint64_t AutoEpoch();
void AutoBrake();
bool AutoDrive(int direction);
void ResetEmergency();
bool StartSerialDiagnostic(bool left_motor, int duty, int hz = 500);
bool StartSerialDiagnostic(bool left_motor, bool right_motor, bool reverse, int duty, int hz, int duration_ms = 500);
bool HandleSerial(std::string_view line);
void Listen(bool enabled);
void Vad(bool speaking);
void Stt(const std::string& text);
void Speaker();
uint64_t Ticket();
bool ValidTicket(uint64_t ticket);
struct McpScope { explicit McpScope(uint64_t ticket); ~McpScope(); McpScope(const McpScope&)=delete; };
void EmergencyStop();
bool WebPress(int direction); bool WebRenew(); void WebRelease();
bool SetSpeed(int percent); int SelectedSpeed(); bool SafetyLocked();
std::string Status();
}
