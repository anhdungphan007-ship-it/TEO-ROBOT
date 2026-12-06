#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
namespace TeoAudio {
void ObserveStt(const std::string& text);
void AuthorizeSerialTest(int kind);
void Tick();
void Init();
void RegisterTools();
void Input(int16_t* out,const int32_t* in,size_t n);
void Output(size_t bytes,int error);
void RxError();
bool Capturing();
bool Busy();
int64_t LastOutput();
uint64_t Samples();
std::string Status();
void StartCapture(int seconds);
void StartTone(int hz);
}
