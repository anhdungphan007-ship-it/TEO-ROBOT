#pragma once
#include <cstdint>
#include <string>
#include "teo_nav.h"
namespace TeoMotor {
void Init();
bool Idle();
bool BeginMaintenance(int owner);
void EndMaintenance(int owner);
void RegisterTools();
void Session(bool open);
void Stop();
void ResetEmergency();
struct View {
  teo::RunMode mode;
  teo::Sweep sweep;
  int left, right, speed, choice;
  const char *reason;
};
View Snapshot();
bool StartNavigation();
bool Scan();
bool SetSleep(bool sleep);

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
