#include "xiaozhi_test.hpp"
#include "teo.hpp"
#include "settings.h"
#include "esp_websocket_client.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_mac.h"
#include "opus.h"
#include <atomic>
#include <algorithm>
#include <cstdio>
#include <cstring>
namespace {
SemaphoreHandle_t mutex;
std::atomic<bool> busy{false},connected{false},hello{false};
std::string state="Chưa chạy thử",stt,answer,session,incoming;
uint32_t sent=0,received=0;
int16_t* audio=nullptr;int audio_count=0;
esp_websocket_client_handle_t ws=nullptr;
struct Lock{Lock(){xSemaphoreTake(mutex,portMAX_DELAY);}~Lock(){xSemaphoreGive(mutex);}};
void message(const std::string&s){Lock l;state=s;}
std::string value(cJSON*o,const char*k){auto*v=cJSON_GetObjectItem(o,k);return cJSON_IsString(v)?v->valuestring:"";}
bool safe(const std::string&s,size_t n){return s.size()<=n&&s.find_first_of("\r\n")==std::string::npos;}
void event(void*,esp_event_base_t,int32_t id,void*data){
 if(id==WEBSOCKET_EVENT_CONNECTED){connected=true;return;}
 if(id==WEBSOCKET_EVENT_DISCONNECTED||id==WEBSOCKET_EVENT_ERROR){connected=false;return;}
 if(id!=WEBSOCKET_EVENT_DATA)return;
 auto*d=static_cast<esp_websocket_event_data_t*>(data);
 if(d->op_code!=1&&d->op_code!=0)return; // no speaker; discard binary TTS, no DAC initialization
 if(d->op_code==1&&d->payload_offset==0)incoming.clear();
 if(d->payload_len>8192||d->data_len<0||incoming.size()+d->data_len>8192){incoming.clear();return;}
 incoming.append(d->data_ptr,d->data_len);
 if(d->payload_offset+d->data_len<d->payload_len||!d->fin)return;
 auto*o=cJSON_ParseWithLength(incoming.data(),incoming.size());std::string type=value(o,"type");
 {Lock l;received++;if(type=="hello"){session=value(o,"session_id");hello=!session.empty();}
  else if(type=="stt"){stt=value(o,"text").substr(0,1000);state="Máy chủ đã trả STT thực";}
  else if(type=="tts"&&value(o,"state")=="sentence_start"){std::string t=value(o,"text");if(answer.size()<3000)answer+=t.substr(0,500)+" ";}
  else if(type=="llm"&&!value(o,"text").empty()){answer=value(o,"text").substr(0,3000);}
 }
 cJSON_Delete(o);incoming.clear();
}
bool send(const std::string&s){return esp_websocket_client_send_text(ws,s.data(),s.size(),pdMS_TO_TICKS(1500))>0;}
std::string listen(const char*phase){auto*o=cJSON_CreateObject();cJSON_AddStringToObject(o,"session_id",session.c_str());cJSON_AddStringToObject(o,"type","listen");cJSON_AddStringToObject(o,"state",phase);if(!strcmp(phase,"start"))cJSON_AddStringToObject(o,"mode","manual");char*p=cJSON_PrintUnformatted(o);std::string s=p?p:"{}";cJSON_free(p);cJSON_Delete(o);return s;}
void worker(void*){
 Settings saved("teo_ai_test");Settings legacy("websocket");
 std::string url=saved.GetString("url",legacy.GetString("url")),token=saved.GetString("token",legacy.GetString("token")),device=saved.GetString("device"),client=saved.GetString("client");
 if(device.empty()){uint8_t mac[6];esp_read_mac(mac,ESP_MAC_WIFI_STA);char d[18];snprintf(d,sizeof(d),"%02x:%02x:%02x:%02x:%02x:%02x",mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);device=d;}
 if(client.empty())client="teo-hardware-test";
 if(url.rfind("wss://",0)!=0||url.find_first_of("?#@\r\n")!=std::string::npos||!safe(token,512)||!safe(device,80)||!safe(client,80)){message("Endpoint/header không hợp lệ");heap_caps_free(audio);audio=nullptr;busy=false;vTaskDelete(nullptr);return;}
 std::string headers="Protocol-Version: 1\r\nDevice-Id: "+device+"\r\nClient-Id: "+client+"\r\n";
 if(!token.empty())headers+=std::string("Authorization: ")+(token.find(' ')==std::string::npos?"Bearer ":"")+token+"\r\n";
 connected=false;hello=false;incoming.clear();
 esp_websocket_client_config_t config{};config.uri=url.c_str();config.headers=headers.c_str();config.crt_bundle_attach=esp_crt_bundle_attach;config.disable_auto_reconnect=true;config.network_timeout_ms=5000;config.task_stack=6144;config.buffer_size=2048;
 ws=esp_websocket_client_init(&config);
 int opus_error=OPUS_OK;OpusEncoder*encoder=nullptr;bool ok=false;
 do{
  if(!ws){message("Không tạo được WebSocket");break;}
  esp_websocket_register_events(ws,WEBSOCKET_EVENT_ANY,event,nullptr);
  if(esp_websocket_client_start(ws)!=ESP_OK){message("Không khởi động được WebSocket");break;}
  for(int t=0;t<100&&!connected;t++)vTaskDelay(pdMS_TO_TICKS(100));
  if(!connected){message("Không kết nối được WSS: kiểm tra Wi-Fi, thời gian TLS, endpoint/token");break;}
  if(!send(R"({"type":"hello","version":1,"transport":"websocket","features":{"mcp":false},"audio_params":{"format":"opus","sample_rate":16000,"channels":1,"frame_duration":60}})")){message("Không gửi được hello");break;}
  for(int t=0;t<100&&!hello&&connected;t++)vTaskDelay(pdMS_TO_TICKS(100));
  if(!hello){message("Máy chủ chưa bắt tay Xiaozhi/session_id; không báo nhận diện thành công");break;}
  encoder=opus_encoder_create(16000,1,OPUS_APPLICATION_VOIP,&opus_error);
  if(!encoder||opus_error!=OPUS_OK){message("Không tạo được Opus encoder");break;}
  opus_encoder_ctl(encoder,OPUS_SET_COMPLEXITY(0));opus_encoder_ctl(encoder,OPUS_SET_BITRATE(16000));
  if(!send(listen("start"))){message("Không gửi được listen/start");break;}
  message("Đang gửi bản ghi I2S thực bằng Opus; loa tắt");
  int16_t frame[960];unsigned char packet[1276];bool failed=false;
  for(int pos=0;pos<audio_count;pos+=960){memset(frame,0,sizeof(frame));memcpy(frame,audio+pos,std::min(960,audio_count-pos)*2);int n=opus_encode(encoder,frame,960,packet,sizeof(packet));if(n<=0||!connected||esp_websocket_client_send_bin(ws,(char*)packet,n,pdMS_TO_TICKS(1500))<0){failed=true;break;} {Lock l;sent++;}vTaskDelay(pdMS_TO_TICKS(60));}
  send(listen("stop"));
  if(failed){message("Gửi âm thanh thất bại; không xác nhận nhận diện");break;}
  for(int t=0;t<200&&connected;t++)vTaskDelay(pdMS_TO_TICKS(100));
  {Lock l;ok=!stt.empty();state=ok?"Đã nhận STT thật; xem văn bản máy chủ":"Hết thời gian chờ STT; chưa xác nhận nhận diện";}
 }while(false);
 if(encoder)opus_encoder_destroy(encoder);
 if(ws){esp_websocket_client_stop(ws);esp_websocket_client_destroy(ws);ws=nullptr;}
 connected=false;heap_caps_free(audio);audio=nullptr;busy=false;
 log_event(ok?"AI test: máy chủ trả văn bản STT thực; không điều khiển motor":"AI test kết thúc; xem trạng thái Dashboard, không giả lập kết quả");vTaskDelete(nullptr);
}
}
void xiaozhi_test_init(){mutex=xSemaphoreCreateMutex();}
cJSON*xiaozhi_test_status(){Lock l;auto*o=cJSON_CreateObject();cJSON_AddBoolToObject(o,"busy",busy);cJSON_AddBoolToObject(o,"connected",connected);cJSON_AddBoolToObject(o,"hello",hello);cJSON_AddStringToObject(o,"state",state.c_str());cJSON_AddStringToObject(o,"stt",stt.c_str());cJSON_AddStringToObject(o,"answer",answer.c_str());cJSON_AddNumberToObject(o,"sent_frames",sent);cJSON_AddNumberToObject(o,"received_messages",received);Settings saved("teo_ai_test"),legacy("websocket");cJSON_AddBoolToObject(o,"configured",!saved.GetString("url",legacy.GetString("url")).empty());return o;}
bool xiaozhi_test_config(cJSON*o,std::string&msg){if(busy){msg="AI đang chạy; chờ kết thúc";return false;}std::string url=value(o,"url"),token=value(o,"token"),device=value(o,"device"),client=value(o,"client");if(url.rfind("wss://",0)!=0||url.find_first_of("?#@")!=std::string::npos||!safe(url,512)||!safe(token,512)||!safe(device,80)||!safe(client,80)){msg="Cần endpoint wss://; không chấp nhận CR/LF hoặc userinfo";return false;}nvs_handle_t h=0;esp_err_t e=nvs_open("teo_ai_test",NVS_READWRITE,&h);if(e!=ESP_OK){msg="Không mở được NVS cấu hình AI";return false;}e=nvs_set_str(h,"url",url.c_str());if(e==ESP_OK&&!token.empty())e=nvs_set_str(h,"token",token.c_str());if(e==ESP_OK&&!device.empty())e=nvs_set_str(h,"device",device.c_str());if(e==ESP_OK&&!client.empty())e=nvs_set_str(h,"client",client.c_str());if(e==ESP_OK)e=nvs_commit(h);nvs_close(h);if(e!=ESP_OK){msg="Lưu NVS AI thất bại";return false;}msg="Đã lưu cấu hình thử riêng; không xóa tài khoản/device của app hoặc namespace Xiaozhi cũ";return true;}
bool xiaozhi_test_run(const int16_t*pcm,int n,std::string&msg){if(busy.exchange(true)){msg="AI đang thử";return false;}Settings saved("teo_ai_test"),legacy("websocket");auto url=saved.GetString("url",legacy.GetString("url"));if(url.rfind("wss://",0)!=0||n<16000){busy=false;msg="Cần cấu hình WSS và ghi WAV ít nhất 1 giây trước";return false;}audio=(int16_t*)heap_caps_malloc(n*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(!audio){busy=false;msg="Thiếu PSRAM";return false;}memcpy(audio,pcm,n*2);audio_count=n;{Lock l;stt.clear();answer.clear();sent=received=0;state="Đang kết nối Xiaozhi WSS";}if(xTaskCreate(worker,"xiaozhi_test",32768,nullptr,3,nullptr)!=pdPASS){heap_caps_free(audio);audio=nullptr;busy=false;msg="Không tạo được task AI";return false;}msg="Đã bắt đầu thử bản ghi INMP441; chờ kết quả máy chủ";return true;}
