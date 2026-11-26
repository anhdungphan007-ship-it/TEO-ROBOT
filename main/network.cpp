#include "cJSON.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "settings.h"
#include "teo.hpp"
#include <algorithm>
#include <atomic>
#include <cstring>
static std::atomic<bool> connected{false};
static bool ntp_started = false, ready = false;
static std::atomic<int64_t> next_retry{0};
static int attempts = 0;
static esp_netif_t *station = nullptr;
static void wifi_event(void *, esp_event_base_t base, int32_t id, void *) {
  if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
    connected = false;
    next_retry = esp_timer_get_time() +
                 int64_t(std::min(60, 2 << std::min(attempts++, 5))) * 1000000;
  }
  if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    connected = true;
    attempts = 0;
    log_event("Wi-Fi đã kết nối; AP quản trị vẫn sẵn sàng");
  }
}
void network_start() {
  ESP_ERROR_CHECK(esp_netif_init());
  ESP_ERROR_CHECK(esp_event_loop_create_default());
  station = esp_netif_create_default_wifi_sta();
  esp_netif_create_default_wifi_ap();
  wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
  init.nvs_enable = 0;
  ESP_ERROR_CHECK(esp_wifi_init(&init));
  ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                             wifi_event, nullptr));
  ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                             wifi_event, nullptr));
  wifi_config_t ap{};
  memcpy(ap.ap.ssid, ap_ssid.data(), ap_ssid.size());
  ap.ap.ssid_len = ap_ssid.size();
  memcpy(ap.ap.password, ap_password.data(), ap_password.size());
  ap.ap.max_connection = 3;
  ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
  ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
  ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
  ESP_ERROR_CHECK(esp_wifi_start());
  ready = true;
  Settings wifi("wifi");
  auto ssid = wifi.GetString("ssid"), pass = wifi.GetString("password");
  if (!ssid.empty())
    network_configure(ssid, pass);
  log_event("AP cấu hình sẵn sàng: 192.168.4.1; mật khẩu/token xem USB serial");
}
bool network_configure(const std::string &ssid, const std::string &password) {
  if (!ready || ssid.empty() || ssid.size() > 32 || password.size() > 63 ||
      (!password.empty() && password.size() < 8))
    return false;
  wifi_config_t config{};
  memcpy(config.sta.ssid, ssid.data(), ssid.size());
  memcpy(config.sta.password, password.data(), password.size());
  esp_wifi_disconnect();
  if (esp_wifi_set_config(WIFI_IF_STA, &config) != ESP_OK)
    return false;
  {
    Settings wifi("wifi", true);
    wifi.SetString("ssid", ssid);
    wifi.SetString("password", password);
  }
  esp_wifi_connect();
  return true;
}
void network_maintenance() {
  if (connected && !ntp_started) {
    esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
    esp_sntp_init();
    ntp_started = true;
  }
  if (!connected && next_retry && esp_timer_get_time() >= next_retry) {
    next_retry = 0;
    esp_wifi_connect();
  }
}
std::string network_json() {
  cJSON *o = cJSON_CreateObject();
  wifi_ap_record_t info{};
  esp_netif_ip_info_t ip{};
  bool up = esp_wifi_sta_get_ap_info(&info) == ESP_OK;
  esp_netif_get_ip_info(station, &ip);
  char address[20];
  snprintf(address, sizeof(address), IPSTR, IP2STR(&ip.ip));
  cJSON_AddBoolToObject(o, "connected", up);
  cJSON_AddStringToObject(o, "ssid", up ? (char *)info.ssid : "");
  cJSON_AddNumberToObject(o, "rssi", up ? info.rssi : 0);
  cJSON_AddStringToObject(o, "ip", address);
  cJSON_AddStringToObject(o, "ap", ap_ssid.c_str());
  char *p = cJSON_PrintUnformatted(o);
  std::string s = p;
  cJSON_free(p);
  cJSON_Delete(o);
  return s;
}
