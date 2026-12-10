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
bool StartSerialDiagnostic(bool left_motor, int duty, int hz = 15000);
void Listen(bool enabled);
void Vad(bool speaking);
void Stt(const std::string& text);
void Speaker();
uint64_t Ticket();
bool ValidTicket(uint64_t ticket);
std::string Status();
}
