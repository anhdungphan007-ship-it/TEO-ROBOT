#include "teo_web.h"
#include "teo_web_policy.h"
#include "teo_web_ui.h"
#include "teo_motor.h"
#include "teo_full.h"
#include "teo_face.h"
#include <esp_http_server.h>
#include <esp_heap_caps.h>
#include <esp_netif.h>
#include <esp_random.h>
#include <esp_log.h>
#include <atomic>
#include <cstdio>
namespace {
httpd_handle_t server=nullptr; // lifecycle only app loop; request handler on HTTP task
std::atomic<bool> enabled{false};
teo_web::Pairing pairing;
teo_web::LeaseOrder order; // reset only while HTTP server stopped
constexpr unsigned heaps=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT;
esp_err_t Reply(httpd_req_t* req,const char* status,const char* body){
 httpd_resp_set_status(req,status);httpd_resp_set_type(req,"application/json");
 httpd_resp_set_hdr(req,"Cache-Control","no-store");return httpd_resp_sendstr(req,body);
}
esp_err_t Page(httpd_req_t* req){
 httpd_resp_set_type(req,"text/html; charset=utf-8");
 httpd_resp_set_hdr(req,"Cache-Control","no-store");
 httpd_resp_set_hdr(req,"X-Content-Type-Options","nosniff");
 httpd_resp_set_hdr(req,"X-Frame-Options","DENY");
 return httpd_resp_send(req,TeoWebPage,sizeof(TeoWebPage)-1);
}
esp_err_t Control(httpd_req_t* req){
 char pin[9]={},client[33]={};
 if(!enabled||httpd_req_get_hdr_value_str(req,"X-TEO-PIN",pin,sizeof(pin))!=ESP_OK||
    httpd_req_get_hdr_value_str(req,"X-TEO-Client",client,sizeof(client))!=ESP_OK||
    !pairing.Authorize(pin,client))return Reply(req,"401 Unauthorized","{\"ok\":false}");
 if(req->content_len==0||req->content_len>32)return Reply(req,"400 Bad Request","{\"ok\":false}");
 char body[33]={};size_t got=0;
 while(got<req->content_len){int n=httpd_req_recv(req,body+got,req->content_len-got);if(n<=0)return Reply(req,"400 Bad Request","{\"ok\":false}");got+=size_t(n);}
 const auto c=teo_web::Parse(std::string_view(body,got));using teo_web::Action;
 bool ok=true;
 switch(c.action){
 case Action::Status:break;
 case Action::Press:ok=order.Press(c.seq)&&TeoMotor::WebPress(c.value);if(!ok)order.Release(c.seq);break;
 case Action::Renew:ok=order.Hold(c.seq)&&TeoMotor::WebRenew();if(!ok)order.Release(c.seq);break;
 case Action::Release:if(c.seq>=order.sequence){order.Release(c.seq);TeoMotor::WebRelease();}break;
 case Action::Stop:case Action::Manual:order.Release(c.seq);TeoMotor::Stop();break;
 case Action::Emergency:order.Release(c.seq);TeoMotor::EmergencyStop();break;
 case Action::Auto:if(c.seq<=order.sequence){ok=false;break;}order.Release(c.seq);TeoMotor::WebRelease();ok=TeoFull::StartAutonomous();break;
 case Action::Speed:ok=TeoMotor::SetSpeed(c.value);break;
 default: return Reply(req,"400 Bad Request","{\"ok\":false}");
 }
 char response[240];
 snprintf(response,sizeof(response),"{\"ok\":%s,\"auto\":%s,\"moving\":%s,\"cm\":%d,\"speed\":%d,\"auto_speed\":40,\"servo\":%d,\"locked\":%s}",
 ok?"true":"false",TeoMotor::AutoEnabled()?"true":"false",TeoMotor::Moving()?"true":"false",TeoFull::Distance(),TeoMotor::SelectedSpeed(),TeoFull::ServoAngle(),(TeoMotor::SafetyLocked()||!TeoFull::MotionAllowed())?"true":"false");
 return Reply(req,"200 OK",response);
}
}
namespace TeoWeb {
bool Enabled(){return enabled.load();}
bool LowMemory(){return enabled&&(heap_caps_get_free_size(heaps)<45000||heap_caps_get_largest_free_block(heaps)<16000);}
void Enable(){
 if(server)return;
 if(heap_caps_get_free_size(heaps)<70000||heap_caps_get_largest_free_block(heaps)<24000){
  TeoFace::Priority("Không đủ RAM bật Wi-Fi",5000);return;
 }
 auto* net=esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");esp_netif_ip_info_t ip={};
 if(!net||esp_netif_get_ip_info(net,&ip)!=ESP_OK||!ip.ip.addr){
  TeoFace::Priority("Chưa kết nối Wi-Fi",4000);return;
 }
 char pin[9];snprintf(pin,sizeof(pin),"%08u",unsigned(esp_random()%100000000u));pairing.Reset(pin);order={};
 httpd_config_t config=HTTPD_DEFAULT_CONFIG();config.server_port=8080;config.ctrl_port=32771;
 config.max_open_sockets=2;config.max_uri_handlers=2;config.stack_size=4096;
 config.recv_wait_timeout=1;config.send_wait_timeout=1;config.lru_purge_enable=true;
 if(httpd_start(&server,&config)!=ESP_OK){server=nullptr;TeoFace::Priority("Không mở được web Wi-Fi",4000);return;}
 httpd_uri_t page={};page.uri="/";page.method=HTTP_GET;page.handler=Page;
 httpd_uri_t control={};control.uri="/control";control.method=HTTP_POST;control.handler=Control;
 if(httpd_register_uri_handler(server,&page)!=ESP_OK||httpd_register_uri_handler(server,&control)!=ESP_OK){
  httpd_stop(server);server=nullptr;return;
 }
 enabled=true;
 char info[104];snprintf(info,sizeof(info),"http://" IPSTR ":8080  Mã: %s",IP2STR(&ip.ip),pin);
 ESP_LOGI("TeoWeb","%s",info);TeoFace::Priority(info,30000);
}
void Disable(){
 enabled=false;TeoMotor::WebRelease();
 if(server){httpd_stop(server);server=nullptr;}
 TeoFace::Priority("Đã tắt điều khiển Wi-Fi",3000);
}
}
