#pragma once
#include <algorithm>
#include <functional>
#include <map>
#include <string>
#include <cstdint>
#include <cassert>
using esp_err_t=int;constexpr int ESP_OK=0;using gpio_num_t=int;using ledc_channel_t=int;
constexpr int LEDC_LOW_SPEED_MODE=0,LEDC_TIMER_10_BIT=10,LEDC_TIMER_0=0,LEDC_AUTO_CLK=0;
struct ledc_timer_config_t{int speed_mode,duty_resolution,timer_num,freq_hz,clk_cfg;};
struct ledc_channel_config_t{int gpio_num,speed_mode,channel,timer_sel,duty;};
inline int pwm[4]={};inline int gpios[4]={};inline int64_t fake_now=0;inline bool fail=false;inline int64_t period=0;
inline int ledc_timer_config(ledc_timer_config_t* t){assert(t->freq_hz==500);return fail?1:0;}
inline unsigned timer_hz = 500;
inline int ledc_set_freq(int, int, unsigned hz) {
  if (fail) return 1;
  for (int duty : pwm) assert(duty == 0);
  timer_hz = hz;
  return ESP_OK;
}
inline bool stuck_readback=false;
inline unsigned ledc_get_duty(int, int channel) { return stuck_readback && channel==0 ? 409 : pwm[channel]; }
inline unsigned ledc_get_freq(int, int) { return timer_hz; }
inline int ledc_channel_config(ledc_channel_config_t* c){gpios[c->channel]=c->gpio_num;pwm[c->channel]=c->duty;return 0;}
inline int ledc_set_duty(int,int ch,int v){pwm[ch]=v;assert(!(pwm[0]&&pwm[1]));assert(!(pwm[2]&&pwm[3]));return fail?1:0;}
inline int ledc_update_duty(int,int){return fail?1:0;}
inline int ledc_stop(int,int c,int){pwm[c]=0;return 0;}
inline int gpio_set_level(int,int){return 0;}
using esp_timer_handle_t=void*;struct esp_timer_create_args_t{void(*callback)(void*);const char*name;};
inline void(*tick)(void*)=nullptr;
inline int esp_timer_create(esp_timer_create_args_t*a,void**h){tick=a->callback;*h=(void*)1;return 0;}
inline int esp_timer_start_periodic(void*,int64_t p){period=p;return 0;}
inline int64_t esp_timer_get_time(){return fake_now*1000;}
using esp_event_base_t=const char*;
constexpr const char* WIFI_EVENT="wifi";constexpr const char* IP_EVENT="ip";
constexpr int WIFI_EVENT_STA_DISCONNECTED=1,IP_EVENT_STA_LOST_IP=2;
inline int esp_event_handler_register(const char*,int,void(*)(void*,const char*,int32_t,void*),void*){return 0;}
inline const char*esp_err_to_name(int){return "test error";}
#define ESP_LOGE(...) ((void)0)
class Settings{public:Settings(const char*,bool){}long GetInt(const char*,int d){return d;}};
using ReturnValue=std::string;
struct TestProperty {std::string text;template<typename T>T value()const{return text;}};
inline constexpr int kPropertyTypeString = 0;
struct Property { Property(const char*, int) {} };
struct PropertyList{TestProperty p; PropertyList() = default; PropertyList(TestProperty value) : p(value) {} PropertyList(std::initializer_list<Property>) {} const TestProperty&operator[](const char*)const{return p;}};
class McpServer{public:std::map<std::string,std::function<ReturnValue(const PropertyList&)>> tools;static McpServer&GetInstance(){static McpServer x;return x;}void AddTool(std::string n,const char*,PropertyList,std::function<ReturnValue(const PropertyList&)>f){tools[n]=f;}};

#define ESP_LOGI(...) ((void)0)
