#pragma once
#include "cJSON.h"
#include <cstddef>
void speaker_init();
bool speaker_packet(const char*,size_t);
bool speaker_rate(int);
bool speaker_active();
void speaker_tts(bool);
cJSON* speaker_status();
bool speaker_control(cJSON*);
