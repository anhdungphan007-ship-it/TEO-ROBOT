#pragma once
#include <cstdint>
#include <string>
#include "teo_nav_policy.h"
namespace TeoMotor {
void Init();
bool Idle();
bool BeginMaintenance(int owner);
void EndMaintenance(int owner);
void RegisterTools();
void Session(bool open);
void Stop();
void ResetEmergency();
void PhysicalStop();
struct MotionView {
  teo::NavMode mode;
  teo::Sweep sweep;
  int speed, left, right, choice;
  int64_t remaining;
  bool locked, online;
  const char *reason;
};
MotionView Snapshot();
bool StartNavigation(bool only_scan);

bool StartSerialDiagnostic(bool left_motor, int duty, int hz = 500);
bool StartSerialDiagnostic(bool left_motor, bool right_motor, bool reverse, int duty, int hz, int duration_ms = 500, bool high_confirmed = false);
void Listen(bool enabled);
void Vad(bool speaking);
void Stt(const std::string& text);
void Speaker();
uint64_t Ticket();
bool ValidTicket(uint64_t ticket);
std::string Status();
}
