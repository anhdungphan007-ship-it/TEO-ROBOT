#pragma once
#include <cstdint>
#include <string>
namespace TeoMotor {
void Init();
bool Idle();
bool BeginMaintenance(int owner);
void EndMaintenance(int owner);
void RegisterTools();
void Session(bool open);
void Stop();
int RangeTick(int cm, int angle, int64_t measured_at, int64_t servo_at,
              bool guard, bool common_safe, int left_angle, int right_angle);
bool AutoEnabled();
bool StartSerialDiagnostic(bool left_motor, int duty, int hz = 500);
bool StartSerialDiagnostic(bool left_motor, bool right_motor, bool reverse, int duty, int hz, int duration_ms = 500);
void Listen(bool enabled);
void Vad(bool speaking);
void Stt(const std::string& text);
void Speaker();
uint64_t Ticket();
bool ValidTicket(uint64_t ticket);
std::string Status();
}
