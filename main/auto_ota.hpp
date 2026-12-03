#pragma once
#include "cJSON.h"
#include "esp_http_server.h"
#include <string>
void auto_ota_start();
cJSON* auto_ota_status();
bool auto_ota_control(cJSON*,std::string&);
int auto_ota_progress();
std::string auto_ota_display();
bool auto_ota_layout_ok();
void auto_ota_boot_valid();

void auto_ota_manual_progress(int value);

bool auto_ota_power_confirmed();
