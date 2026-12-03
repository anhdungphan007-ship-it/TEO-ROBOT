#pragma once
#include "cJSON.h"
#include "esp_http_server.h"
#include <string>
void vehicle_safe_boot();
void vehicle_start();
void vehicle_register(httpd_handle_t);
cJSON *vehicle_status();
void vehicle_stop_all(const char *reason);
bool vehicle_begin_ota();
void vehicle_end_ota();

bool vehicle_acquire_safe_ota();
bool vehicle_health();
