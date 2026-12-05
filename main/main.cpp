#include "cJSON.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "esp_psram.h"
#include "esp_random.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "settings.h"
#include "teo.hpp"
#include "vehicle_service.hpp"
#include "hardware_test.hpp"
#include "xiaozhi_test.hpp"
#include "auto_ota.hpp"
#include "esp_flash.h"
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
teo::Robot robot;
teo::Scheduler scheduler;
SemaphoreHandle_t state_mutex;
bool storage_ok = false;
int64_t simulation_deadline = 0;
std::string admin_token, ap_password, ap_ssid;
static std::deque<std::string> events;
static SemaphoreHandle_t log_mutex;
std::string load_data(const char *key, const std::string &fallback) {
  nvs_handle_t h;
  if (nvs_open_from_partition("robot_data", "teo", NVS_READONLY, &h) != ESP_OK)
    return fallback;
  size_t n = 0;
  std::string s = fallback;
  bool blob = strcmp(key, "map") == 0;
  esp_err_t read = blob ? nvs_get_blob(h,key,nullptr,&n) : nvs_get_str(h,key,nullptr,&n);
  if (read == ESP_OK && n <= 200000) {
    s.resize(n);
    read = blob ? nvs_get_blob(h,key,s.data(),&n) : nvs_get_str(h,key,s.data(),&n);
    if(read != ESP_OK) s=fallback;
    else if(!blob && !s.empty()) s.pop_back();
  }
  nvs_close(h);
  return s;
}
bool save_data(const char *key, const std::string &value) {
  if (!storage_ok)
    return false;
  nvs_handle_t h;
  if (nvs_open_from_partition("robot_data", "teo", NVS_READWRITE, &h) != ESP_OK)
    return false;
  esp_err_t e = strcmp(key,"map")==0 ? nvs_set_blob(h,key,value.data(),value.size()) : nvs_set_str(h, key, value.c_str());
  if (e == ESP_OK)
    e = nvs_commit(h);
  nvs_close(h);
  return e == ESP_OK;
}
void log_event(const std::string &s) {
  ESP_LOGI("TEO", "%s", s.c_str());
  if (!log_mutex)
    return;
  xSemaphoreTake(log_mutex, portMAX_DELAY);
  events.push_back(std::to_string(esp_timer_get_time() / 1000000) +
                   "s: " + s.substr(0, 220));
  if (events.size() > 80)
    events.pop_front();
  xSemaphoreGive(log_mutex);
}
std::string log_json() {
  cJSON *a = cJSON_CreateArray();
  xSemaphoreTake(log_mutex, portMAX_DELAY);
  for (auto &s : events)
    cJSON_AddItemToArray(a, cJSON_CreateString(s.c_str()));
  xSemaphoreGive(log_mutex);
  char *p = cJSON_PrintUnformatted(a);
  std::string out = p ? p : "[]";
  cJSON_free(p);
  cJSON_Delete(a);
  return out;
}
static std::string random_hex(int bytes) {
  std::string s;
  char b[3];
  for (int i = 0; i < bytes; i++) {
    snprintf(b, sizeof(b), "%02x", unsigned(esp_random() & 255));
    s += b;
  }
  return s;
}
static void* json_alloc(size_t n) {
  void* p = heap_caps_malloc(n,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : heap_caps_malloc(n,MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
extern "C" void app_main() {
  printf("TEO boot stage: app_main reset_reason=%d\n",int(esp_reset_reason()));
  vehicle_safe_boot();
  cJSON_Hooks hooks{json_alloc,heap_caps_free};
  cJSON_InitHooks(&hooks);
  state_mutex = xSemaphoreCreateMutex();
  log_mutex = xSemaphoreCreateMutex();
  // Never erase user settings automatically on NVS errors.
  esp_err_t main_nvs = nvs_flash_init();
  storage_ok = nvs_flash_init_partition("robot_data") == ESP_OK;
  if (main_nvs != ESP_OK)
    log_event("NVS Wi-Fi lỗi: giữ dữ liệu, dùng AP phục hồi");
  admin_token = load_data("admin");
  if (admin_token.empty()) {
    admin_token = random_hex(16);
    save_data("admin", admin_token);
  }
  ap_password = load_data("ap_password");
  if (ap_password.empty()) {
    ap_password = random_hex(6);
    save_data("ap_password", ap_password);
  }
  ap_ssid = "TEO-ROBOT-" + admin_token.substr(0, 6);
  printf("\nTEO SETUP Wi-Fi: %s / %s\nDashboard admin token: %s\n",
         ap_ssid.c_str(), ap_password.c_str(), admin_token.c_str());
  setenv("TZ", "ICT-7", 1);
  tzset();
  cJSON *schedules = cJSON_Parse(load_data("schedules", "[]").c_str());
  if (cJSON_IsArray(schedules)) {
    int i = 0;
    cJSON *v;
    cJSON_ArrayForEach(v, schedules) {
      if (i >= 8)
        break;
      auto &e = scheduler.entries[i++];
      auto enabled = cJSON_GetObjectItem(v, "enabled"),
           minute = cJSON_GetObjectItem(v, "minute"),
           days = cJSON_GetObjectItem(v, "days"),
           text = cJSON_GetObjectItem(v, "text");
      if (cJSON_IsNumber(minute) && minute->valueint >= 0 &&
          minute->valueint < 1440 && cJSON_IsNumber(days) &&
          days->valueint >= 0 && days->valueint <= 127 &&
          cJSON_IsString(text)) {
        e.enabled = cJSON_IsTrue(enabled);
        e.minute = minute->valueint;
        e.days = days->valueint;
        e.text = std::string(text->valuestring).substr(0, 180);
      }
    }
  }
  cJSON_Delete(schedules);
  log_event("TÈO 0.4.0-test.6: 4WD GPIO4/5/6/7; TFT12/11/10/9/14; I2S15/16/17");
  lab_load();
  xiaozhi_reserve_stack();
  network_start();
  vehicle_start();
  auto_ota_start();
  log_event("Boot stage: hardware init after NVS/Wi-Fi/vehicle safety");
  hardware_start();
  web_start();
  esp_task_wdt_add(nullptr);
  bool accepted = false;
  while (true) {
    esp_task_wdt_reset();
    network_maintenance();
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    if (simulation_deadline && esp_timer_get_time() > simulation_deadline) {
      robot.stop();
      simulation_deadline = 0;
    }
    lab.tick(esp_timer_get_time());
    time_t now = time(nullptr);
    tm t;
    localtime_r(&now, &t);
    auto messages = scheduler.tick(now, int((now + 7 * 3600) / 86400),
                                   t.tm_wday, t.tm_hour * 60 + t.tm_min);
    xSemaphoreGive(state_mutex);
    for (auto &m : messages)
      log_event("Lịch nhắc (chưa có loa, không di chuyển): " + m);
    // Confirm only after core services and storage pass 60 seconds; Internet
    // and peripherals are not prerequisites.
    if (!accepted && esp_timer_get_time() > 60000000 && storage_ok &&
        main_nvs == ESP_OK && auto_ota_layout_ok() && vehicle_health()) {
      esp_ota_img_states_t s;
      const auto *p = esp_ota_get_running_partition();
      bool valid=true;
      if (esp_ota_get_state_partition(p, &s) == ESP_OK &&
          s == ESP_OTA_IMG_PENDING_VERIFY)
        valid=esp_ota_mark_app_valid_cancel_rollback()==ESP_OK;
      if(valid){auto_ota_boot_valid();accepted = true;}
      log_event("Hoàn tất kiểm tra dịch vụ nền 60 giây");
    }
    if(!accepted&&esp_timer_get_time()>90000000){esp_ota_img_states_t s;if(esp_ota_get_state_partition(esp_ota_get_running_partition(),&s)==ESP_OK&&s==ESP_OTA_IMG_PENDING_VERIFY){vehicle_stop_all("boot_health_failed");log_event("Core self-test failed; request rollback");esp_ota_mark_app_invalid_rollback_and_reboot();}}
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}


