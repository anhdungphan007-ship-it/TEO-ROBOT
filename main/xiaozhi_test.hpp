#pragma once
#include "cJSON.h"
#include <cstdint>
#include <string>
void xiaozhi_test_init();
cJSON* xiaozhi_test_status();
bool xiaozhi_test_config(cJSON*,std::string&);
bool xiaozhi_test_run(const int16_t*,int,std::string&);

bool xiaozhi_discover(cJSON*,std::string&);

bool xiaozhi_busy();
void xiaozhi_cancel();

void xiaozhi_reserve_stack();
