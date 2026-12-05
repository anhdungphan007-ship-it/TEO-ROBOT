#include "cJSON.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "settings.h"
#include "mdns.h"
#include <ctime>
#include "lwip/netdb.h"
#include "esp_log.h"
#include <vector>
#include "teo.hpp"
#include <algorithm>
#include <atomic>
#include <cstring>
static std::atomic<bool> connected{
  false 
}
;
static bool ntp_started = false, ready = false;
static int64_t ntp_retry=0;
static std::atomic<int> dns_result{-1};
static void dns_probe(void*) {
 addrinfo *a=nullptr; dns_result=getaddrinfo("api.tenclass.net",nullptr,nullptr,&a); if(a)freeaddrinfo(a);
 log_event("DNS Xiaozhi result="+std::to_string(dns_result.load())); vTaskDelete(nullptr);
}
static std::atomic<int64_t> next_retry{
  0 
}
;
static int attempts = 0;
static std::atomic<int64_t> https_time{
  0 
}
;
static bool mdns_ok=false;
static SemaphoreHandle_t scan_mutex;
static std::atomic<bool> scanning{
  false 
}
;
static std::string scan_result="[]";
static std::atomic<int> scan_error{
  ESP_OK 
}
;
static esp_netif_t *station = nullptr;
static void wifi_event(void *, esp_event_base_t base, int32_t id, void *) {
  if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
    connected = false;
    next_retry = esp_timer_get_time() + int64_t(std::min(60, 2 << std::min(attempts++, 5))) * 1000000;
  }
  if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    connected = true;
    attempts = 0;
    ntp_retry=0;
    xTaskCreate(dns_probe,"dns_probe",4096,nullptr,1,nullptr);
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
  ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event, nullptr));
  ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event, nullptr));
  wifi_config_t ap{
  }
  ;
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
  scan_mutex=xSemaphoreCreateMutex();
  if(mdns_init()==ESP_OK){
    mdns_ok=mdns_hostname_set("teo")==ESP_OK;
    mdns_instance_name_set("TEO Robot");
    mdns_service_add(nullptr,"_http","_tcp",80,nullptr,0);
  }
  Settings wifi("wifi");
  auto ssid = wifi.GetString("ssid"), pass = wifi.GetString("password");
  if (!ssid.empty()) network_configure(ssid, pass);
  log_event("AP cấu hình sẵn sàng: 192.168.4.1; mật khẩu/token xem USB serial");
}
bool network_configure(const std::string &ssid, const std::string &password) {
  if (!ready || ssid.empty() || ssid.size() > 32 || password.size() > 63 || (!password.empty() && password.size() < 8)) return false;
  wifi_config_t config{
  }
  ;
  memcpy(config.sta.ssid, ssid.data(), ssid.size());
  memcpy(config.sta.password, password.data(), password.size());
  esp_wifi_disconnect();
  if (esp_wifi_set_config(WIFI_IF_STA, &config) != ESP_OK) return false;
  {
    Settings wifi("wifi", true);
    wifi.SetString("ssid", ssid);
    wifi.SetString("password", password);
  }
  next_retry=esp_timer_get_time()+5000000;
  esp_wifi_connect();
  return true;
}
void network_maintenance() {
  if (connected && (!ntp_started || (time(nullptr)<1704067200 && esp_timer_get_time()>ntp_retry))) {
    if(ntp_started)esp_sntp_stop();
    esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "time.google.com");
    esp_sntp_setservername(1, "time.cloudflare.com");
    esp_sntp_setservername(2, "pool.ntp.org");
    esp_sntp_set_sync_interval(3600000);
    esp_sntp_init();
    ntp_started = true;
    ntp_retry=esp_timer_get_time()+120000000;
    log_event("NTP: bắt đầu/retry 3 máy chủ; TLS vẫn xác thực chứng chỉ");
  }
  if (!connected && next_retry && esp_timer_get_time() >= next_retry) {
    next_retry = esp_timer_get_time()+5000000;
    esp_wifi_connect();
  }
}
std::string network_json() {
  cJSON *o = cJSON_CreateObject();
  wifi_ap_record_t info{
  }
  ;
  esp_netif_ip_info_t ip{
  }
  ;
  bool up = esp_wifi_sta_get_ap_info(&info) == ESP_OK;
  esp_netif_get_ip_info(station, &ip);
  char address[20];
  snprintf(address, sizeof(address), IPSTR, IP2STR(&ip.ip));
  char gateway[20],dns[48];
  snprintf(gateway,sizeof(gateway),IPSTR,IP2STR(&ip.gw));
  esp_netif_dns_info_t di{};esp_netif_get_dns_info(station,ESP_NETIF_DNS_MAIN,&di);
  snprintf(dns,sizeof(dns),IPSTR,IP2STR(&di.ip.u_addr.ip4));
  cJSON_AddStringToObject(o,"gateway",gateway);
  cJSON_AddStringToObject(o,"dns",dns);
  cJSON_AddNumberToObject(o,"dns_probe",dns_result.load());
  cJSON_AddNumberToObject(o,"unix_time",time(nullptr));
  cJSON_AddBoolToObject(o,"clock_valid",time(nullptr)>=1704067200);
  cJSON_AddBoolToObject(o,"mdns",mdns_ok);
  cJSON_AddStringToObject(o,"hostname","teo.local");
  cJSON_AddBoolToObject(o,"ntp",esp_sntp_get_sync_status()==SNTP_SYNC_STATUS_COMPLETED);
  cJSON_AddStringToObject(o,"internet",https_time>0&&esp_timer_get_time()/1000-https_time.load()<300000?"HTTPS reachable recently":"not_verified");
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
bool network_sta_connected(){
  return connected.load();
}
void network_note_https(bool ok){
  if(ok)https_time=esp_timer_get_time()/1000;
}
static void scan_task(void*){
  wifi_scan_config_t cfg{
  }
  ;
  cfg.show_hidden=false;
  auto err=esp_wifi_scan_start(&cfg,true);
  auto*a=cJSON_CreateArray();
  if(err==ESP_OK){
    uint16_t n=20;
    wifi_ap_record_t records[20]{
    }
    ;
    if(esp_wifi_scan_get_ap_records(&n,records)==ESP_OK)for(int i=0;i<n;i++){
      auto*o=cJSON_CreateObject();
      cJSON_AddStringToObject(o,"ssid",(char*)records[i].ssid);
      cJSON_AddNumberToObject(o,"rssi",records[i].rssi);
      cJSON_AddBoolToObject(o,"secured",records[i].authmode!=WIFI_AUTH_OPEN);
      cJSON_AddItemToArray(a,o);
    }
  }
  scan_error=err;
  char*p=cJSON_PrintUnformatted(a);
  xSemaphoreTake(scan_mutex,portMAX_DELAY);
  scan_result=p?p:"[]";
  xSemaphoreGive(scan_mutex);
  cJSON_free(p);
  cJSON_Delete(a);
  scanning=false;
  vTaskDelete(nullptr);
}
static esp_err_t scan_handler(httpd_req_t*r){
  if(!authorize(r))return ESP_OK;
  if(r->content_len>0){
    char discard[64];
    int left=r->content_len;
    if(left>64)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Body too large");
    while(left>0){
      int n=httpd_req_recv(r,discard,std::min(left,64));
      if(n<=0)return ESP_FAIL;
      left-=n;
    }
  }
  if(r->method==HTTP_POST&&!scanning.exchange(true)){
    if(xTaskCreate(scan_task,"wifi_scan",4096,nullptr,2,nullptr)!=pdPASS)scanning=false;
  }
  auto*o=cJSON_CreateObject();
  cJSON_AddBoolToObject(o,"scanning",scanning);
  cJSON_AddStringToObject(o,"error",esp_err_to_name((esp_err_t)scan_error.load()));
  xSemaphoreTake(scan_mutex,portMAX_DELAY);
  cJSON_AddItemToObject(o,"networks",cJSON_Parse(scan_result.c_str()));
  xSemaphoreGive(scan_mutex);
  char*p=cJSON_PrintUnformatted(o);
  httpd_resp_set_type(r,"application/json");
  auto e=httpd_resp_send(r,p?p:"{}",HTTPD_RESP_USE_STRLEN);
  cJSON_free(p);
  cJSON_Delete(o);
  return e;
}
void network_register(httpd_handle_t s){
  for(auto method:{
    HTTP_GET,HTTP_POST 
  }
  ){
    httpd_uri_t u{
    }
    ;
    u.uri="/api/wifi/scan";
    u.method=method;
    u.handler=scan_handler;
    ESP_ERROR_CHECK(httpd_register_uri_handler(s,&u));
  }
}
