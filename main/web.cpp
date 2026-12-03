#include "cJSON.h"
#include "esp_app_desc.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "esp_psram.h"
#include "esp_timer.h"
#include "teo.hpp"
#include "vehicle_service.hpp"
#include "hardware_test.hpp"
#include <cmath>
#include <cstring>
#include <ctime>
extern const char dashboard_start[] asm("_binary_dashboard_html_start");
static esp_err_t json(httpd_req_t *r, const std::string &s) {
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  httpd_resp_set_hdr(r, "X-Content-Type-Options", "nosniff");
  return httpd_resp_send(r, s.c_str(), s.size());
}
bool authorize(httpd_req_t *r) {
  char h[80] = {};
  if (httpd_req_get_hdr_value_str(r, "X-TEO-Token", h, sizeof(h)) != ESP_OK ||
      admin_token.size() != 32 || strlen(h) != 32) {
    httpd_resp_send_err(r, HTTPD_401_UNAUTHORIZED,
                        "Chưa có token Dashboard; nhập token đã lưu ở trang đăng nhập");
    return false;
  }
  unsigned diff = 0;
  for (int i = 0; i < 32; i++)
    diff |= h[i] ^ admin_token[i];
  if (diff) {
    httpd_resp_send_err(r, HTTPD_401_UNAUTHORIZED, "Token không hợp lệ");
    return false;
  }
  return true;
}
static cJSON *body(httpd_req_t *r, int max = 16384) {
  if (r->content_len <= 0 || r->content_len > max)
    return nullptr;
  std::string s(r->content_len, '\0');
  int n = 0;
  while (n < r->content_len) {
    int got = httpd_req_recv(r, s.data() + n, r->content_len - n);
    if (got <= 0)
      return nullptr;
    n += got;
  }
  return cJSON_ParseWithLength(s.data(), s.size());
}
static const char *str(cJSON *o, const char *key) {
  auto *v = cJSON_GetObjectItem(o, key);
  return cJSON_IsString(v) ? v->valuestring : "";
}
static bool number(cJSON *o, const char *key, int min, int max, int &out) {
  auto *v = cJSON_GetObjectItem(o, key);
  if (!cJSON_IsNumber(v) || !std::isfinite(v->valuedouble) ||
      v->valuedouble != v->valueint || v->valueint < min || v->valueint > max)
    return false;
  out = v->valueint;
  return true;
}
static esp_err_t route(httpd_req_t *r) {
  if (!strcmp(r->uri, "/legacy")) {
    httpd_resp_set_type(r, "text/html; charset=utf-8");
    httpd_resp_set_hdr(
        r, "Content-Security-Policy",
        "default-src 'self'; script-src 'unsafe-inline'; style-src "
        "'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'");
    return httpd_resp_send(r, dashboard_start, HTTPD_RESP_USE_STRLEN);
  }
  if (!authorize(r))
    return ESP_OK;
  if (!strcmp(r->uri, "/api/status")) {
    uint32_t flash = 0;
    esp_flash_get_size(nullptr, &flash);
    cJSON *o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "version", esp_app_get_description()->version);
    cJSON_AddStringToObject(o, "board", "esp32s3-n16r8");
    cJSON_AddStringToObject(o, "idf", esp_app_get_description()->idf_ver);
    cJSON_AddNumberToObject(o, "uptime", esp_timer_get_time() / 1000000);
    cJSON_AddNumberToObject(
        o, "ram",
        heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    cJSON_AddNumberToObject(o, "psram_total",
                            esp_psram_is_initialized() ? esp_psram_get_size()
                                                       : 0);
    cJSON_AddNumberToObject(o, "psram_free",
                            heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    cJSON_AddNumberToObject(o, "flash", flash);
    cJSON_AddBoolToObject(o, "storage_ok", storage_ok);
    cJSON_AddBoolToObject(o, "time_valid", time(nullptr) >= 1704067200);
    cJSON_AddNumberToObject(o, "epoch", time(nullptr));
    cJSON_AddItemToObject(o, "wifi", cJSON_Parse(network_json().c_str()));
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    cJSON_AddItemToObject(o, "lab", lab_state());
    cJSON_AddNumberToObject(o, "sim_left", robot.motor.left);
    cJSON_AddNumberToObject(o, "sim_right", robot.motor.right);
    xSemaphoreGive(state_mutex);
    cJSON_AddItemToObject(o, "vehicle", vehicle_status());
    char *p = cJSON_PrintUnformatted(o);
    auto e = json(r, p);
    cJSON_free(p);
    cJSON_Delete(o);
    return e;
  }
  if (!strcmp(r->uri, "/api/logs"))
    return json(r, log_json());
  if (!strcmp(r->uri, "/api/schedules") && r->method == HTTP_GET)
    return json(r, load_data("schedules", "[]"));
  if (!strcmp(r->uri, "/api/map") && r->method == HTTP_GET)
    return json(
        r, load_data("map",
                     "{\"calibrated\":false,\"rooms\":[{\"id\":\"A\",\"name\":"
                     "\"Phòng bếp\"},{\"id\":\"B\",\"name\":\"Hành "
                     "lang\"},{\"id\":\"C\",\"name\":\"Phòng "
                     "khách\"},{\"id\":\"E\",\"name\":\"Phòng ngủ "
                     "Dona\"},{\"id\":\"F\",\"name\":\"Phòng ngủ Cà phê\"}]}"));
  cJSON *o = body(r, !strcmp(r->uri, "/api/map") ? 180000 : 16384);
  if (!o)
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST,
                               "JSON không hợp lệ hoặc quá lớn");
  std::string result = "Đã lưu";
  bool ok = true;
  if (!strcmp(r->uri, "/api/lab")) {
    if (!strcmp(str(o,"action"),"config")) vehicle_stop_all("lab_configuration_changed");
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    ok = lab_request(o,result);
    xSemaphoreGive(state_mutex);
    log_event("Lab: " + result);
  } else if (!strcmp(r->uri, "/api/command")) {
    // Legacy endpoint cannot bypass the Lab emergency latch or safety checks.
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    std::string cmd = str(o,"command");
    std::array<int,4> pwm{};
    bool supported = true;
    if(cmd=="Đi tới") pwm={30,30,30,30};
    else if(cmd=="Đi lùi") pwm={-30,-30,-30,-30};
    else if(cmd=="Quay trái") pwm={-20,20,-20,20};
    else if(cmd=="Quay phải") pwm={20,-20,20,-20};
    else if(cmd!="stop" && cmd!="Dừng lại") supported=false;
    ok = supported && lab.drive(pwm,esp_timer_get_time());
    robot.stop(); simulation_deadline=0;
    result=supported?("SIMULATION ONLY: "+lab.reason+"; no GPIO output. Use Xe & Den /api/vehicle"):"Navigation unavailable";
    xSemaphoreGive(state_mutex);
    log_event(result);
  } else if (!strcmp(r->uri, "/api/ack")) {
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    scheduler.acknowledge();
    xSemaphoreGive(state_mutex);
    result = "Đã xác nhận lịch nhắc";
  } else if (!strcmp(r->uri, "/api/wifi")) {
    ok = network_configure(str(o, "ssid"), str(o, "password"));
    result = ok ? "Đang kết nối Wi-Fi; AP vẫn hoạt động"
                : "SSID hoặc mật khẩu không hợp lệ";
  } else if (!strcmp(r->uri, "/api/schedules")) {
    std::array<teo::Schedule, 8> parsed;
    int count = 0;
    ok = cJSON_IsArray(o) && cJSON_GetArraySize(o) <= 8;
    cJSON *v;
    if (ok)
      cJSON_ArrayForEach(v, o) {
        auto &e = parsed[count++];
        int minute, days;
        if (!number(v, "minute", 0, 1439, minute) ||
            !number(v, "days", 0, 127, days) || strlen(str(v, "text")) > 180 ||
            !strlen(str(v, "text"))) {
          ok = false;
          break;
        }
        e.minute = minute;
        e.days = days;
        e.text = str(v, "text");
        e.enabled = cJSON_IsTrue(cJSON_GetObjectItem(v, "enabled"));
        e.room = str(v, "room");
      }
    if (ok) {
      char *p = cJSON_PrintUnformatted(o);
      ok = save_data("schedules", p);
      cJSON_free(p);
      if (ok) {
        xSemaphoreTake(state_mutex, portMAX_DELAY);
        scheduler.entries = parsed;
        xSemaphoreGive(state_mutex);
      }
    }
  } else if (!strcmp(r->uri, "/api/map")) {
    int w = 0, h = 0;
    auto *cells = cJSON_GetObjectItem(o, "cells"),
         *res = cJSON_GetObjectItem(o, "resolution");
    ok = number(o, "width", 1, 256, w) && number(o, "height", 1, 256, h) &&
         cJSON_IsNumber(res) && std::isfinite(res->valuedouble) &&
         res->valuedouble > 0 && res->valuedouble <= 10 &&
         cJSON_IsArray(cells) && cJSON_GetArraySize(cells) == w * h &&
         cJSON_IsTrue(cJSON_GetObjectItem(o, "calibrated"));
    if (ok) {
      cJSON *cell;
      cJSON_ArrayForEach(cell, cells) {
        if (!cJSON_IsNumber(cell) ||
            (cell->valueint != 0 && cell->valueint != 1 &&
             cell->valueint != 2) ||
            cell->valuedouble != cell->valueint) {
          ok = false;
          break;
        }
      }
    }
    if (ok) {
      char *p = cJSON_PrintUnformatted(o);
      ok = save_data("map", p);
      cJSON_free(p);
    }
    result = ok ? "Đã lưu bản đồ; định vị/di chuyển thật vẫn khóa"
                : "Bản đồ không hợp lệ";
  } else
    ok = false;
  cJSON_Delete(o);
  if (!ok)
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, result.c_str());
  cJSON *reply = cJSON_CreateObject();
  cJSON_AddStringToObject(reply, "message", result.c_str());
  char *p = cJSON_PrintUnformatted(reply);
  auto e = json(r, p);
  cJSON_free(p);
  cJSON_Delete(reply);
  return e;
}
void web_start() {
  httpd_config_t c = HTTPD_DEFAULT_CONFIG();
  c.stack_size = 12288;
  c.max_uri_handlers = 36;
  c.recv_wait_timeout = 10;
  c.lru_purge_enable = true;
  httpd_handle_t server = nullptr;
  ESP_ERROR_CHECK(httpd_start(&server, &c));
  const char *gets[] = {"/legacy", "/api/status", "/api/logs", "/api/schedules",
                        "/api/map"};
  for (auto path : gets) {
    httpd_uri_t u{};
    u.uri = path;
    u.method = HTTP_GET;
    u.handler = route;
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &u));
  }
  const char *posts[] = {"/api/command", "/api/wifi", "/api/schedules",
                         "/api/map", "/api/ack", "/api/lab"};
  for (auto path : posts) {
    httpd_uri_t u{};
    u.uri = path;
    u.method = HTTP_POST;
    u.handler = route;
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &u));
  }
  httpd_uri_t u{};
  u.uri = "/api/ota";
  u.method = HTTP_POST;
  u.handler = ota_upload;
  ESP_ERROR_CHECK(httpd_register_uri_handler(server, &u));
  vehicle_register(server);
  hardware_register(server);
  network_register(server);
  log_event("Web Dashboard sẵn sàng");
}


