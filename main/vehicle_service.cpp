#include "vehicle_service.hpp"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_task_wdt.h"
#include "esp_log.h"
#include <cstdio>
#include "esp_timer.h"
#include "esp_wifi.h"
#include "teo.hpp"
#include "vehicle.hpp"
#include <algorithm>
#include <atomic>
#include <climits>
#include <cmath>
#include <cstring>
namespace {
  teo::Vehicle car;
  SemaphoreHandle_t mutex;
  bool motor_initialized = false, light_initialized = false;
  std::atomic<bool> safety_ready{
    false 
  }
  ;
  int light_pins[2] = {
    -1, -1 
  }
  ;
  constexpr int motor_pins[4] = {
    4,5,6,7 
  }
  ;
  static_assert(motor_pins[0]==4 && motor_pins[1]==5 && motor_pins[2]==6 && motor_pins[3]==7, "v4 fixed left/right wiring");
  int applied_percent[6] = {
    -1, -1, -1, -1, -1, -1 
  }
  ;
  int peak_percent[4] = {
    0, 0, 0, 0 
  }
  , peak_duty[4] = {
    0, 0, 0, 0 
  }
  ;
  esp_err_t last_pwm_error = ESP_OK;
  uint32_t received_commands = 0, rejected_commands = 0;
  std::string last_action = "none", last_result = "boot_disarmed";
  int64_t last_command_ms = 0;
  const char *source_name(teo::ControlSource s) {
    return s == teo::ControlSource::Phone ? "phone" : s == teo::ControlSource::Voice ? "voice" : "none";
  }
  int64_t now_ms() {
    return esp_timer_get_time() / 1000;
  }
  struct Lock {
    Lock() {
      xSemaphoreTake(mutex, portMAX_DELAY);
    }
    ~Lock() {
      xSemaphoreGive(mutex);
    }
  }
  ;
  bool pwm_channel(int gpio, int channel, ledc_timer_t timer) {
    ledc_channel_config_t c{
    }
    ;
    c.gpio_num = gpio;
    c.speed_mode = LEDC_LOW_SPEED_MODE;
    c.channel = static_cast<ledc_channel_t>(channel);
    c.timer_sel = timer;
    c.duty = 0;
    c.hpoint = 0;
    last_pwm_error = ledc_channel_config(&c);
    if (last_pwm_error == ESP_OK && channel < 4) last_pwm_error = gpio_input_enable(static_cast<gpio_num_t>(gpio));
    applied_percent[channel] = last_pwm_error == ESP_OK ? 0 : -1;
    if (last_pwm_error != ESP_OK) ESP_LOGE("TEO_PWM", "init GPIO%d channel=%d error=%s", gpio, channel, esp_err_to_name(last_pwm_error));
    return last_pwm_error == ESP_OK;
  }
  bool timer(ledc_timer_t id, int freq) {
    ledc_timer_config_t c{
    }
    ;
    c.speed_mode = LEDC_LOW_SPEED_MODE;
    c.duty_resolution = LEDC_TIMER_8_BIT;
    c.timer_num = id;
    c.freq_hz = freq;
    c.clk_cfg = LEDC_AUTO_CLK;
    last_pwm_error = ledc_timer_config(&c);
    if (last_pwm_error != ESP_OK) ESP_LOGE("TEO_PWM", "timer=%d freq=%d error=%s", int(id), freq, esp_err_to_name(last_pwm_error));
    return last_pwm_error == ESP_OK;
  }
  bool duty(int channel, int percent) {
    percent = std::clamp(percent, 0, 100);
    if (applied_percent[channel] == percent) return true;
    auto c = static_cast<ledc_channel_t>(channel);
    esp_err_t error = ledc_set_duty(LEDC_LOW_SPEED_MODE, c, percent * 255 / 100);
    if (error == ESP_OK) error = ledc_update_duty(LEDC_LOW_SPEED_MODE, c);
    if (error != ESP_OK) {
      last_pwm_error = error;
      ESP_LOGE("TEO_PWM", "channel=%d requested=%d%% error=%s", channel, percent, esp_err_to_name(error));
      return false;
    }
    applied_percent[channel] = percent;
    return true;
  }
  void outputs() {
    auto p = car.output();
    bool ok = true;
    if (motor_initialized) for (int a = 0; a < 2; a++) {
      // Clear the opposite leg before setting the active leg. Do not pulse
      // both legs off on every 20 ms tick when duty has not changed.
      if (p[a] >= 0) {
        ok = duty(a * 2 + 1, 0) && ok;
        if (ok) ok = duty(a * 2, p[a]);
      }
      else {
        ok = duty(a * 2, 0) && ok;
        if (ok) ok = duty(a * 2 + 1, -p[a]);
      }
    }
    if (light_initialized) for (int a = 0; a < 2; a++) if (light_pins[a] >= 0) ok = duty(4 + a, car.light_output(now_ms(), a)) && ok;
    if (!ok) {
      car.disarm("pwm_write_failure");
      if (motor_initialized) for (int c = 0; c < 4; c++) ledc_stop(LEDC_LOW_SPEED_MODE, static_cast<ledc_channel_t>(c), 0);
      if (light_initialized) for (int i = 0; i < 2; i++) if (light_pins[i] >= 0) ledc_stop(LEDC_LOW_SPEED_MODE, static_cast<ledc_channel_t>(4 + i), 0);
      motor_initialized = light_initialized = false;
      std::fill(std::begin(applied_percent), std::end(applied_percent), -1);
      log_event("Lỗi ghi PWM; đã khóa đầu ra, không tự chạy lại");
    }
    if (motor_initialized) for (int i = 0; i < 4; i++) if (applied_percent[i] > peak_percent[i]) {
      peak_percent[i] = applied_percent[i];
      peak_duty[i] = int(ledc_get_duty(LEDC_LOW_SPEED_MODE, static_cast<ledc_channel_t>(i)));
    }
    static std::array<int, 2> previous{
      {
        0, 0 
      }
    }
    ;
    auto actual = car.output();
    if (actual != previous) {
      ESP_LOGI("TEO_PWM", "output rear=%d%% front=%d%% armed=%d reason=%s", actual[0], actual[1], int(car.armed), car.reason.c_str());
      previous = actual;
    }
  }
  bool pins_free(bool lights, std::string &error) {
    // Existing peripheral reservations come from the saved lab configuration.
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    for (int d = 0; d < teo::device_count; d++) {
      if (d >= 3 && d <= 8) continue;
      // Legacy four-wheel simulation is not a physical adapter.
      if (!lab.config.devices[d].enabled) continue;
      for (int p : lab.config.devices[d].pins) if (p >= 0) {
        bool conflict = false;
        for (int m : motor_pins) if (p == m) conflict = true;
        if (lights) for (int l : car.config.light_gpio) if (l >= 0 && p == l) conflict = true;
        if (conflict) {
          error = "Xung đột GPIO " + std::to_string(p) + " với " + teo::device_names[d];
          xSemaphoreGive(state_mutex);
          return false;
        }
      }
    }
    xSemaphoreGive(state_mutex);
    return true;
  }
  bool initialize_motor() {
    if (motor_initialized) return true;
    if (!timer(LEDC_TIMER_2, 1000)) return false;
    for (int i = 0; i < 4; i++) if (!pwm_channel(motor_pins[i], i, LEDC_TIMER_2)) {
      for (int j = 0; j < i; j++) ledc_stop(LEDC_LOW_SPEED_MODE, static_cast<ledc_channel_t>(j), 0);
      return false;
    }
    motor_initialized = true;
    outputs();
    return true;
  }
  bool initialize_lights() {
    if (!timer(LEDC_TIMER_3, 2000)) return false;
    for (int i = 0; i < 2; i++) {
      int p = car.config.light_gpio[i];
      if (light_pins[i] >= 0 && light_pins[i] != p) {
        ledc_stop(LEDC_LOW_SPEED_MODE, static_cast<ledc_channel_t>(4 + i), 0);
        gpio_reset_pin(static_cast<gpio_num_t>(light_pins[i]));
        light_pins[i] = -1;
      }
      if (p >= 0 && !pwm_channel(p, 4 + i, LEDC_TIMER_3)) return false;
      light_pins[i] = p;
    }
    light_initialized = true;
    outputs();
    return true;
  }
  const char *string(cJSON *o, const char *k) {
    auto *v = cJSON_GetObjectItemCaseSensitive(o, k);
    return cJSON_IsString(v) ? v->valuestring : "";
  }
  bool flag(cJSON *o, const char *k) {
    return cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o, k));
  }
  bool integer(cJSON *o, const char *k, int lo, int hi, int &result) {
    auto *v = cJSON_GetObjectItemCaseSensitive(o, k);
    if (!cJSON_IsNumber(v) || !std::isfinite(v->valuedouble) || v->valuedouble != v->valueint || v->valueint < lo || v->valueint > hi) return false;
    result = v->valueint;
    return true;
  }
  cJSON *read_body(httpd_req_t *r) {
    if (r->content_len < 1 || r->content_len > 8192) return nullptr;
    std::string s(r->content_len, '\0');
    int total = 0;
    while (total < r->content_len) {
      int n = httpd_req_recv(r, s.data() + total, r->content_len - total);
      if (n <= 0) return nullptr;
      total += n;
    }
    return cJSON_ParseWithLength(s.data(), s.size());
  }
  esp_err_t respond(httpd_req_t *r, cJSON *o) {
    httpd_resp_set_type(r, "application/json");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    char *text = cJSON_PrintUnformatted(o);
    auto result = httpd_resp_send(r, text ? text : "{}", HTTPD_RESP_USE_STRLEN);
    cJSON_free(text);
    cJSON_Delete(o);
    return result;
  }
  bool action(cJSON *o, bool voice, std::string &message) {
    const std::string a = string(o, "action"), session = string(o, "session");
    int sequence = 0;
    integer(o, "sequence", 1, INT_MAX, sequence);
    auto source = voice ? teo::ControlSource::Voice : teo::ControlSource::Phone;
    if (a == "stop") {
      car.emergency();
      message = "STOP đã khóa; cần mở lại bằng điện thoại";
      return true;
    }
    if (a == "release") {
      if (sequence < 1) return false;
      car.release(source, session, sequence);
      message = "Đã ghi nhận thả nút cho phiên này";
      return true;
    }
    if (a == "heartbeat") {
      bool ok = car.heartbeat(source, session, now_ms());
      message = ok ? "heartbeat" : "Không có lệnh đang chạy của phiên này";
      return ok;
    }
    if (a == "disconnect") {
      car.disconnect(source, session);
      message = "Đã ngắt phiên";
      return true;
    }
    if (a == "speaking") {
      if (!voice) {
        message = "Trạng thái TTS chỉ từ cầu nối Xiaozhi";
        return false;
      }
      car.ai_speaking(flag(o, "active"), now_ms());
      message = "Đã nhận trạng thái TTS";
      return true;
    }
    if (a == "reset") {
      if (voice) {
        message = "AI không được mở khóa motor";
        return false;
      }
      car.clear_emergency();
      message = "Đã xóa STOP; đầu ra vẫn khóa";
      return true;
    }
    if (a == "arm") {
      if (!safety_ready) {
        message = "Task an toàn chưa sẵn sàng";
        return false;
      }
      if (voice) {
        message = "AI không được mở khóa motor";
        return false;
      }
      bool free = pins_free(false, message);
      if (!car.arm(flag(o, "wiring_confirmed"), flag(o, "wheels_lifted"), free, message)) return false;
      if (!initialize_motor()) {
        car.disarm("pwm_init_failed");
        message = "Khởi tạo PWM thất bại; motor khóa";
        return false;
      }
      message = "Đã mở motor; vẫn dừng, PWM 0–100%; bắt đầu thử ở 20%";
      return true;
    }
    if (a == "arm_lights") {
      message="Đèn chưa lắp; GPIO4/5 đã dành cho motor trái";
      return false;
      if (!safety_ready) {
        message = "Task an toàn chưa sẵn sàng";
        return false;
      }
      if (voice) {
        message = "AI không được mở khóa đèn";
        return false;
      }
      bool free = pins_free(true, message);
      if (!car.arm_lights(flag(o, "voltage_confirmed"), flag(o, "polarity_confirmed"), flag(o, "resistor_confirmed"), free, message)) return false;
      if (!initialize_lights()) {
        car.disable_lights();
        message = "PWM đèn lỗi";
        return false;
      }
      message = "Đã cho phép đèn; mặc định đang tắt";
      return true;
    }
    if (a == "disable") {
      car.disarm("user_disarmed");
      message = "Đã khóa motor và đèn";
      return true;
    }
    if (a == "config") {
      if (voice) {
        message = "AI không được thay cấu hình đấu dây";
        return false;
      }
      auto c = car.config;
      int rear, front, pulse, l0, l1;
      if (!integer(o, "rear_speed", 0, 100, rear) || !integer(o, "front_speed", 0, 100, front) || !integer(o, "front_ms", 50, 500, pulse) || !integer(o, "light_gpio0", -1, 5, l0) || !integer(o, "light_gpio1", -1, 5, l1)) {
        message = "Cấu hình số không hợp lệ";
        return false;
      }
      int extra;
      if(integer(o,"startup_pwm",0,100,extra))c.startup_pwm=extra;
      if(integer(o,"startup_ms",0,300,extra))c.startup_ms=extra;
      if(integer(o,"ramp_step",1,10,extra))c.ramp_step=extra;
      c.rear_speed = rear;
      c.front_speed = front;
      c.front_ms = pulse;
      c.invert_rear = flag(o, "invert_rear");
      c.invert_front = flag(o, "invert_front");
      c.combined_calibrated = flag(o, "combined_calibrated");
      c.auto_light = flag(o, "auto_light");
      c.speaking_blink = flag(o, "speaking_blink");
      c.light_gpio = {
        l0, l1 
      }
      ;
      if (!car.configure(c, message)) return false;
      if (!pins_free(true, message)) return false;
      char *text = cJSON_PrintUnformatted(o);
      bool saved = text && save_data("vehicle_v4", text);
      cJSON_free(text);
      message = saved ? "Đã lưu cấu hình; cần xác nhận lại trước khi mở đầu ra" : "Không lưu được NVS; đầu ra khóa";
      return saved;
    }
    if (a == "test_motor") {
      if (voice) {
        message = "Chỉ kiểm thử từ Dashboard, không qua AI";
        return false;
      }
      int axis, direction, percent, duration;
      if (sequence < 1 || !integer(o, "motor", 0, 1, axis) || !integer(o, "direction", -1, 1, direction) || direction == 0 || !integer(o, "pwm", 0, 100, percent) || !integer(o, "duration_ms", 100, 400, duration)) {
        message = "Thông số kiểm thử không hợp lệ";
        return false;
      }
      bool ok = car.test_motor(source, session, sequence, axis, direction, percent, duration, now_ms(), message);
      if (ok) message = "Đã nhận test motor " + std::string(axis == 0 ? "trái" : "phải") + "; PWM mục tiêu " + std::to_string(percent) + "%, tối đa " + std::to_string(duration) + " ms; cần quan sát/đo điện thực tế";
      return ok;
    }
    if (a == "sides" && !voice) {
      int left,right,duration;
      if(sequence<1 || !integer(o,"left",-1,1,left) || !integer(o,"right",-1,1,right) || !integer(o,"duration_ms",1,3000,duration)) {
        message="Thông số bên trái/phải không hợp lệ";
        return false;
      }
      return car.drive(source,session,sequence,left,right,duration,now_ms(),message);
    }
    if (a == "drive") {
      int rd, fd, duration;
      if (sequence < 1 || !integer(o, "rear", -1, 1, rd) || !integer(o, "front", -1, 1, fd) || !integer(o, "duration_ms", 1, 3000, duration)) {
        message = "Hướng/thời lượng/sequence không hợp lệ";
        return false;
      }
      // Compatibility API rear=translation, front=turn; new physical sides.
      int left=std::clamp(rd+fd,-1,1), right=std::clamp(rd-fd,-1,1);
      bool ok = car.drive(source, session, sequence, left, right, duration, now_ms(), message);
      if (ok) message = "Đã nhận lệnh có giới hạn; không có phản hồi góc/khoảng cách";
      return ok;
    }
    if (a == "light") {
      int level, group;
      if (!integer(o, "brightness", 0, 100, level) || !integer(o, "group", 0, 1, group)) {
        message = "Nhóm/độ sáng không hợp lệ";
        return false;
      }
      bool ok = car.lights(flag(o, "enabled"), flag(o, "blink"), level, message, group);
      if (ok) message = "Đã cập nhật PWM đèn; chưa có phản hồi cảm biến";
      return ok;
    }
    if (a == "phrase") {
      if (sequence < 1 || strlen(string(o, "text")) > 240) {
        message = "Thiếu sequence/văn bản quá dài";
        return false;
      }
      return teo::apply_phrase(car, string(o, "text"), source, session, sequence, now_ms(), message);
    }
    message = "Hành động không được cho phép";
    return false;
  }
  void record_command(cJSON *o, bool voice, bool ok, const std::string &message) {
    received_commands++;
    if (!ok) rejected_commands++;
    last_action = string(o, "action");
    if (last_action.empty() || last_action.size() > 32 || !std::all_of(last_action.begin(), last_action.end(), [](char c) {
      return (c >= 'a' && c <= 'z') || c == '_'; 
    }
    )) last_action = "invalid";
    if (ok && (last_action == "drive" || last_action == "test_motor")) {
      std::fill(std::begin(peak_percent), std::end(peak_percent), 0);
      std::fill(std::begin(peak_duty), std::end(peak_duty), 0);
    }
    last_result = message;
    last_command_ms = now_ms();
    if (last_action != "heartbeat") log_event("RX " + std::string(voice ? "MCP" : "Dashboard") + " action=" + last_action + " result=" + (ok ? "OK" : "REJECT") + " armed=" + std::to_string(car.armed) + " rear=" + std::to_string(car.output()[0]) + " front=" + std::to_string(car.output()[1]) + " reason=" + car.reason + " message=" + message);
  }
  esp_err_t handle(httpd_req_t *r) {
    if (!authorize(r)) {
      ESP_LOGW("TEO_VEHICLE", "request rejected: authentication");
      return ESP_OK;
    }
    if (r->method == HTTP_GET) return respond(r, vehicle_status());
    auto *o = read_body(r);
    if (!o) {
      ESP_LOGW("TEO_VEHICLE", "request rejected: invalid JSON or body length");
      return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "Invalid JSON");
    }
    std::string message;
    bool ok;
    {
      Lock lock;
      ok = action(o, false, message);
      outputs();
      if (car.reason == "pwm_write_failure") {
        ok = false;
        message = "PWM lỗi, đầu ra đã khóa";
      }
      record_command(o, false, ok, message);
    }
    cJSON_Delete(o);
    auto *result = cJSON_CreateObject();
    cJSON_AddBoolToObject(result, "ok", ok);
    cJSON_AddStringToObject(result, "message", message.c_str());
    return respond(r, result);
  }
  // JSON-RPC MCP endpoint for an authenticated local Xiaozhi companion bridge.
  // It is not reachable from the public cloud without that bridge; no arbitrary
  // GPIO tools.
  esp_err_t mcp(httpd_req_t *r) {
    if (!authorize(r)) return ESP_OK;
    auto *req = read_body(r);
    if (!req) return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "Invalid JSON");
    auto *reply = cJSON_CreateObject();
    cJSON_AddStringToObject(reply, "jsonrpc", "2.0");
    auto *id = cJSON_GetObjectItem(req, "id");
    if (!id) {
      cJSON_Delete(req);
      cJSON_Delete(reply);
      return httpd_resp_send(r, nullptr, 0);
    }
    cJSON_AddItemToObject(reply, "id", cJSON_Duplicate(id, true));
    std::string method = string(req, "method");
    if (method == "initialize") {
      auto *result = cJSON_AddObjectToObject(reply, "result");
      cJSON_AddStringToObject(result, "protocolVersion", "2024-11-05");
      cJSON_AddObjectToObject(cJSON_AddObjectToObject(result, "capabilities"), "tools");
      auto *info = cJSON_AddObjectToObject(result, "serverInfo");
      cJSON_AddStringToObject(info, "name", "teo-vehicle");
      cJSON_AddStringToObject(info, "version", "0.3.0");
    }
    else if (method == "tools/list") {
      auto *result = cJSON_AddObjectToObject(reply, "result");
      auto *tools = cJSON_AddArrayToObject(result, "tools");
      const char *schemas[] = {
        R"({"name":"self.vehicle.command","description":"Điều khiển xe Tèo: motor sau tiến/lùi, motor trước xoay theo xung. STOP luôn ưu tiên. Không biết góc/khoảng cách thực. Cần điện thoại đã mở khóa an toàn và cầu nối có heartbeat.","inputSchema":{"type":"object","properties":{"action":{"type":"string","enum":["drive","stop","light","phrase","speaking","heartbeat","disconnect"]},"rear":{"type":"integer","minimum":-1,"maximum":1},"front":{"type":"integer","minimum":-1,"maximum":1},"duration_ms":{"type":"integer","minimum":1,"maximum":3000},"text":{"type":"string","maxLength":240},"brightness":{"type":"integer","minimum":0,"maximum":100},"enabled":{"type":"boolean"},"blink":{"type":"boolean"},"group":{"type":"integer","minimum":0,"maximum":1},"active":{"type":"boolean"},"session":{"type":"string","maxLength":48},"sequence":{"type":"integer","minimum":1}},"required":["action"],"additionalProperties":false}})" 
      }
      ;
      for (auto s : schemas) cJSON_AddItemToArray(tools, cJSON_Parse(s));
    }
    else if (method == "tools/call") {
      auto *params = cJSON_GetObjectItem(req, "params");
      std::string name = string(params, "name"), message;
      bool ok = false;
      if (name == "self.vehicle.command") {
        Lock lock;
        auto *args = cJSON_GetObjectItem(params, "arguments");
        ok = action(args, true, message);
        outputs();
        if (car.reason == "pwm_write_failure") {
          ok = false;
          message = "PWM lỗi, đầu ra đã khóa";
        }
        record_command(args, true, ok, message);
      }
      else message = "Unknown tool";
      auto *result = cJSON_AddObjectToObject(reply, "result");
      cJSON_AddBoolToObject(result, "isError", !ok);
      auto *text = cJSON_CreateObject();
      cJSON_AddStringToObject(text, "type", "text");
      cJSON_AddStringToObject(text, "text", message.c_str());
      cJSON_AddItemToArray(cJSON_AddArrayToObject(result, "content"), text);
      if (message != "heartbeat") log_event(std::string("MCP: ") + message);
    }
    else {
      auto *error = cJSON_AddObjectToObject(reply, "error");
      cJSON_AddNumberToObject(error, "code", -32601);
      cJSON_AddStringToObject(error, "message", "Method not found");
    }
    cJSON_Delete(req);
    return respond(r, reply);
  }
  void task(void *) {
    safety_ready = esp_task_wdt_add(nullptr) == ESP_OK;
    if (!safety_ready) log_event("Watchdog task an toàn chưa sẵn sàng; không mở đầu ra");
    for (;;) {
      wifi_ap_record_t info{
      }
      ;
      wifi_sta_list_t peers{
      }
      ;
      bool wifi = esp_wifi_sta_get_ap_info(&info) == ESP_OK || (esp_wifi_ap_get_sta_list(&peers) == ESP_OK && peers.num > 0);
      {
        Lock lock;
        car.tick(now_ms(), wifi);
        outputs();
      }
      if (safety_ready) esp_task_wdt_reset();
      vTaskDelay(pdMS_TO_TICKS(20));
    }
  }
}
// namespace
cJSON *vehicle_status() {
  Lock lock;
  auto *o = cJSON_CreateObject();
  cJSON_AddStringToObject(o, "version", "0.4.0-test.6");
  cJSON_AddBoolToObject(o, "motor_initialized", motor_initialized);
  cJSON_AddBoolToObject(o, "safety_ready", safety_ready.load());
  cJSON_AddStringToObject(o, "last_pwm_error", esp_err_to_name(last_pwm_error));
  cJSON_AddNumberToObject(o, "received_commands", received_commands);
  cJSON_AddNumberToObject(o, "rejected_commands", rejected_commands);
  cJSON_AddNumberToObject(o, "last_command_ms", last_command_ms);
  cJSON_AddStringToObject(o, "last_action", last_action.c_str());
  cJSON_AddStringToObject(o, "last_result", last_result.c_str());
  cJSON_AddNumberToObject(o, "pwm_frequency_hz", 1000);
  cJSON_AddNumberToObject(o, "pwm_resolution_bits", 8);
  auto *pins = cJSON_AddArrayToObject(o, "motor_gpio");
  for (int i = 0; i < 4; i++) {
    auto *pin = cJSON_CreateObject();
    cJSON_AddItemToArray(pins, pin);
    cJSON_AddNumberToObject(pin, "driver_input", i + 1);
    cJSON_AddNumberToObject(pin, "gpio", motor_pins[i]);
    cJSON_AddNumberToObject(pin, "channel", i);
    cJSON_AddNumberToObject(pin, "last_peak_percent", peak_percent[i]);
    cJSON_AddNumberToObject(pin, "last_peak_duty_readback", peak_duty[i]);
    cJSON_AddBoolToObject(pin, "initialized", motor_initialized);
    cJSON_AddNumberToObject(pin, "applied_percent", motor_initialized ? applied_percent[i] : 0);
    cJSON_AddNumberToObject(pin, "duty_readback", motor_initialized ? int(ledc_get_duty(LEDC_LOW_SPEED_MODE, static_cast<ledc_channel_t>(i))) : -1);
    cJSON_AddNumberToObject(pin, "sample_level", motor_initialized ? gpio_get_level(static_cast<gpio_num_t>(motor_pins[i])) : -1);
  }
  cJSON_AddStringToObject(o, "drive_model", "differential_4wd_shared_side");
  cJSON_AddBoolToObject(o, "armed", car.armed);
  cJSON_AddBoolToObject(o, "estop", car.estop);
  cJSON_AddBoolToObject(o, "light_armed", car.light_armed);
  cJSON_AddStringToObject(o, "owner", source_name(car.owner));
  cJSON_AddStringToObject(o, "reason", car.reason.c_str());
  cJSON_AddNumberToObject(o,"left_pwm",car.output()[0]);
  cJSON_AddNumberToObject(o,"right_pwm",car.output()[1]);
  cJSON_AddNumberToObject(o, "rear_pwm", car.output()[0]);
  cJSON_AddNumberToObject(o, "front_pwm", car.output()[1]);
  cJSON_AddNumberToObject(o, "light0", car.light_output(now_ms(), 0));
  cJSON_AddNumberToObject(o, "light1", car.light_output(now_ms(), 1));
  auto *c = cJSON_AddObjectToObject(o, "config");
  cJSON_AddNumberToObject(c,"startup_pwm",car.config.startup_pwm);
  cJSON_AddNumberToObject(c,"startup_ms",car.config.startup_ms);
  cJSON_AddNumberToObject(c,"ramp_step",car.config.ramp_step);
  cJSON_AddNumberToObject(c, "rear_speed", car.config.rear_speed);
  cJSON_AddNumberToObject(c, "front_speed", car.config.front_speed);
  cJSON_AddNumberToObject(c, "front_ms", car.config.front_ms);
  cJSON_AddBoolToObject(c, "invert_rear", car.config.invert_rear);
  cJSON_AddBoolToObject(c, "invert_front", car.config.invert_front);
  cJSON_AddBoolToObject(c, "combined_calibrated", car.config.combined_calibrated);
  cJSON_AddBoolToObject(c, "auto_light", car.config.auto_light);
  cJSON_AddBoolToObject(c, "speaking_blink", car.config.speaking_blink);
  cJSON_AddNumberToObject(c, "light_gpio0", car.config.light_gpio[0]);
  cJSON_AddNumberToObject(c, "light_gpio1", car.config.light_gpio[1]);
  cJSON_AddStringToObject(o, "xiaozhi", "phone_websocket_mcp_bridge");
  return o;
}
void vehicle_safe_boot(){
  for(int pin:motor_pins){
    gpio_reset_pin((gpio_num_t)pin);
    gpio_set_level((gpio_num_t)pin,0);
    gpio_set_direction((gpio_num_t)pin,GPIO_MODE_OUTPUT);
  }
}
void vehicle_start() {
  mutex = xSemaphoreCreateMutex();
  vehicle_safe_boot();
  ESP_LOGI("TEO_VEHICLE", "boot 0.4.0-test.6: LEFT GPIO4/5; RIGHT GPIO6/7; outputs DISARMED");
  auto *saved = cJSON_Parse(load_data("vehicle_v4", "{}").c_str());
  auto c = car.config;
  c.differential=true;
  c.rear_speed=c.front_speed=20;
  int v;
  if(integer(saved,"startup_pwm",0,100,v))c.startup_pwm=v;
  if(integer(saved,"startup_ms",0,300,v))c.startup_ms=v;
  if(integer(saved,"ramp_step",1,10,v))c.ramp_step=v;
  if (integer(saved, "rear_speed", 0, 100, v)) c.rear_speed = v;
  if (integer(saved, "front_speed", 0, 100, v)) c.front_speed = v;
  if (integer(saved, "front_ms", 50, 500, v)) c.front_ms = v;
  c.invert_rear = flag(saved, "invert_rear");
  c.invert_front = flag(saved, "invert_front");
  c.combined_calibrated = flag(saved, "combined_calibrated");
  c.auto_light = flag(saved, "auto_light");
  c.speaking_blink = flag(saved, "speaking_blink");
  if (integer(saved, "light_gpio0", -1, 5, v)) c.light_gpio[0] = v;
  if (integer(saved, "light_gpio1", -1, 5, v)) c.light_gpio[1] = v;
  std::string error;
  c.light_gpio={
    -1,-1 
  }
  ;
  // GPIO4/5 now motors; never restore legacy lights
  car.configure(c, error);
  car.disarm("boot_disarmed");
  cJSON_Delete(saved);
  const bool created = xTaskCreate(task, "vehicle_safety", 4096, nullptr, 8, nullptr) == pdPASS;
  if (!created) {
    log_event("Không tạo được task an toàn; không mở motor");
  }
}
void vehicle_register(httpd_handle_t server) {
  for (auto method : {
    HTTP_GET, HTTP_POST 
  }
  ) {
    httpd_uri_t u{
    }
    ;
    u.uri = "/api/vehicle";
    u.method = method;
    u.handler = handle;
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &u));
  }
  httpd_uri_t m{
  }
  ;
  m.uri = "/api/mcp";
  m.method = HTTP_POST;
  m.handler = mcp;
  ESP_ERROR_CHECK(httpd_register_uri_handler(server, &m));
}
void vehicle_stop_all(const char *reason) {
  Lock lock;
  car.disarm(reason);
  outputs();
}
bool vehicle_begin_ota() {
  Lock lock;
  bool moving = car.moving();
  car.begin_update();
  outputs();
  return !moving;
}
void vehicle_end_ota() {
  Lock lock;
  car.finish_update();
  outputs();
}
bool vehicle_acquire_safe_ota(){
  Lock lock;
  if(car.updating_now()||car.armed||car.moving()||!safety_ready)return false;
  car.begin_update();
  outputs();
  return true;
}
bool vehicle_health(){
  return safety_ready.load();
}
