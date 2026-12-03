#pragma once
#include "esp_http_server.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "robot.hpp"
#include <string>
extern teo::Robot robot;
extern teo::Scheduler scheduler;
extern SemaphoreHandle_t state_mutex;
extern bool storage_ok;
extern int64_t simulation_deadline;
extern std::string admin_token, ap_password, ap_ssid;
void log_event(const std::string &s);
std::string log_json();
bool save_data(const char *key, const std::string &value);
std::string load_data(const char *key, const std::string &fallback = "");
void network_start();
bool network_configure(const std::string &ssid, const std::string &password);
void network_maintenance();
std::string network_json();
void web_start();
esp_err_t ota_upload(httpd_req_t *req);
bool authorize(httpd_req_t *req);


#include "lab.hpp"
#include "cJSON.h"
extern teo::Lab lab;
void lab_load();
cJSON* lab_state();
bool lab_request(cJSON*,std::string&);

bool network_sta_connected();
void network_note_https(bool ok);
void network_register(httpd_handle_t);
