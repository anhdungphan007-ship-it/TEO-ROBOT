#include "xiaozhi_test.hpp"
#include "teo.hpp"
#include "settings.h"
#include "esp_websocket_client.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_mac.h"
#include "opus.h"
#include "speaker.hpp"
#include "secure_http.hpp"
#include "ota_policy.hpp"
#include "esp_random.h"
#include <atomic>
#include <algorithm>
#include <cstdio>
#include <cstring>
namespace {
  SemaphoreHandle_t mutex;
  StackType_t* reserved_stack=nullptr;
  StaticTask_t* reserved_control=nullptr;
  TaskHandle_t ai_task=nullptr;
  std::atomic<bool> busy{
    false 
  }
  ,connected{
    false 
  }
  ,hello{
    false 
  }
  ;
  std::string state="Chưa chạy thử",stt,answer,session,incoming,activation,discovery_url;
  uint32_t sent=0,received=0;
  std::atomic<int> last_tls{0},last_http{0},last_errno{0};
  std::atomic<bool> tts_done{false},cancelled{false};
  std::string binary;
  int16_t* audio=nullptr;
  int audio_count=0;
  esp_websocket_client_handle_t ws=nullptr;
  struct Lock{
    Lock(){
      xSemaphoreTake(mutex,portMAX_DELAY);
    }
    ~Lock(){
      xSemaphoreGive(mutex);
    }
  }
  ;
  void message(const std::string&s){
    {Lock l;state=s;}
    log_event("Xiaozhi: "+s);
  }
  std::string value(cJSON*o,const char*k){
    auto*v=cJSON_GetObjectItem(o,k);
    return cJSON_IsString(v)?v->valuestring:"";
  }
  bool safe(const std::string&s,size_t n){
    return s.size()<=n&&s.find_first_of("\r\n")==std::string::npos;
  }
  void event(void*,esp_event_base_t,int32_t id,void*data){
    if(id==WEBSOCKET_EVENT_CONNECTED){
      connected=true;
      return;
    }
    if(id==WEBSOCKET_EVENT_ERROR){
      auto*d=static_cast<esp_websocket_event_data_t*>(data);
      if(d){last_tls=d->error_handle.esp_tls_stack_err;last_http=d->error_handle.esp_ws_handshake_status_code;last_errno=d->error_handle.esp_transport_sock_errno;}
      log_event("Xiaozhi WSS error TLS="+std::to_string(last_tls.load())+" HTTP="+std::to_string(last_http.load())+" errno="+std::to_string(last_errno.load()));
    }
    if(id==WEBSOCKET_EVENT_DISCONNECTED||id==WEBSOCKET_EVENT_ERROR){
      connected=false;
      return;
    }
    if(id!=WEBSOCKET_EVENT_DATA)return;
    auto*d=static_cast<esp_websocket_event_data_t*>(data);
    if(d->op_code==2 || (d->op_code==0&&!binary.empty())){
      if(d->op_code==2&&d->payload_offset==0)binary.clear();
      if(d->payload_len>1500||d->data_len<0||binary.size()+d->data_len>1500){binary.clear();return;}
      binary.append(d->data_ptr,d->data_len);
      if(d->payload_offset+d->data_len>=d->payload_len&&d->fin){speaker_packet(binary.data(),binary.size());binary.clear();}
      return;
    }
    if(d->op_code!=1&&d->op_code!=0)return;
    if(d->op_code==1&&d->payload_offset==0)incoming.clear();
    if(d->payload_len>8192||d->data_len<0||incoming.size()+d->data_len>8192){
      incoming.clear();
      return;
    }
    incoming.append(d->data_ptr,d->data_len);
    if(d->payload_offset+d->data_len<d->payload_len||!d->fin)return;
    auto*o=cJSON_ParseWithLength(incoming.data(),incoming.size());
    std::string type=value(o,"type");
    {
      Lock l;
      received++;
      if(type=="hello"){
        session=value(o,"session_id");
        auto*ap=cJSON_GetObjectItem(o,"audio_params");
        auto*sr=cJSON_GetObjectItem(ap,"sample_rate");
        auto*ch=cJSON_GetObjectItem(ap,"channels");
        bool supported=(!cJSON_IsNumber(ch)||ch->valueint==1)&&(value(ap,"format").empty()||value(ap,"format")=="opus");
        if(cJSON_IsNumber(sr))supported=supported&&speaker_rate(sr->valueint);
        hello=!session.empty()&&supported;
        if(!supported)state="Máy chủ trả audio format/rate chưa hỗ trợ";
      }
      else if(type=="stt"){
        stt=value(o,"text").substr(0,1000);
        state="Máy chủ đã trả STT thực";
      }
      else if(type=="tts"&&value(o,"state")=="start"){speaker_tts(true);state="Đang trả lời";}
      else if(type=="tts"&&value(o,"state")=="stop"){speaker_tts(false);tts_done=true;}
      else if(type=="tts"&&value(o,"state")=="sentence_start"){
        std::string t=value(o,"text");
        if(answer.size()<3000)answer+=t.substr(0,500)+" ";
      }
      else if(type=="llm"&&!value(o,"text").empty()){
        answer=value(o,"text").substr(0,3000);
      }
    }
    cJSON_Delete(o);
    incoming.clear();
  }
  bool send(const std::string&s){
    return esp_websocket_client_send_text(ws,s.data(),s.size(),pdMS_TO_TICKS(1500))>0;
  }
  std::string listen(const char*phase){
    auto*o=cJSON_CreateObject();
    cJSON_AddStringToObject(o,"session_id",session.c_str());
    cJSON_AddStringToObject(o,"type","listen");
    cJSON_AddStringToObject(o,"state",phase);
    if(!strcmp(phase,"start"))cJSON_AddStringToObject(o,"mode","manual");
    char*p=cJSON_PrintUnformatted(o);
    std::string s=p?p:"{}";
    cJSON_free(p);
    cJSON_Delete(o);
    return s;
  }
  void run_session(){
    log_event("AI task started: internal free="+std::to_string(heap_caps_get_free_size(MALLOC_CAP_INTERNAL))+" largest="+std::to_string(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)));
    Settings saved("teo_ai_test");
    Settings legacy("websocket");
    std::string url=saved.GetString("url",legacy.GetString("url")),token=saved.GetString("token",legacy.GetString("token")),device=saved.GetString("device"),client=saved.GetString("client");
    if(device.empty()){
      uint8_t mac[6];
      esp_read_mac(mac,ESP_MAC_WIFI_STA);
      char d[18];
      snprintf(d,sizeof(d),"%02x:%02x:%02x:%02x:%02x:%02x",mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);
      device=d;
    }
    if(client.empty())client="teo-hardware-test";
    if(url.rfind("wss://",0)!=0||url.find_first_of("?#@\r\n")!=std::string::npos||!safe(token,512)||!safe(device,80)||!safe(client,80)){
      message("Endpoint/header không hợp lệ");
      heap_caps_free(audio);
      audio=nullptr;
      busy=false;
      return;
    }
    std::string headers="Protocol-Version: 1\r\nDevice-Id: "+device+"\r\nClient-Id: "+client+"\r\n";
    if(!token.empty())headers+=std::string("Authorization: ")+(token.find(' ')==std::string::npos?"Bearer ":"")+token+"\r\n";
    connected=false;
    hello=false;
    incoming.clear();
    esp_websocket_client_config_t config{
    }
    ;
    config.uri=url.c_str();
    config.headers=headers.c_str();
    config.crt_bundle_attach=esp_crt_bundle_attach;
    config.disable_auto_reconnect=true;
    config.network_timeout_ms=5000;
    config.task_stack=6144;
    config.buffer_size=2048;
    int opus_error=OPUS_OK;
    OpusEncoder*encoder=nullptr;
    bool ok=false;
    for(int attempt=0;attempt<3&&!ok;attempt++){
      connected=false;
      hello=false;
      incoming.clear();
      ws=esp_websocket_client_init(&config);
      tts_done=false;
      do{
        if(!ws){
          message("Không tạo được WebSocket");
          break;
        }
        esp_websocket_register_events(ws,WEBSOCKET_EVENT_ANY,event,nullptr);
        if(esp_websocket_client_start(ws)!=ESP_OK){
          message("Không khởi động được WebSocket");
          break;
        }
        for(int t=0;t<100&&!cancelled&&!connected;t++)vTaskDelay(pdMS_TO_TICKS(100));
        if(!connected){
          message("WSS thất bại: TLS="+std::to_string(last_tls.load())+" HTTP="+std::to_string(last_http.load())+" errno="+std::to_string(last_errno.load()));
          break;
        }
        if(!send(R"({"type":"hello","version":1,"transport":"websocket","features":{"mcp":false},"audio_params":{"format":"opus","sample_rate":16000,"channels":1,"frame_duration":60}})")){
          message("Không gửi được hello");
          break;
        }
        for(int t=0;t<100&&!cancelled&&!hello&&connected;t++)vTaskDelay(pdMS_TO_TICKS(100));
        if(!hello){
          message("Máy chủ chưa bắt tay Xiaozhi/session_id; không báo nhận diện thành công");
          break;
        }
        encoder=opus_encoder_create(16000,1,OPUS_APPLICATION_VOIP,&opus_error);
        if(!encoder||opus_error!=OPUS_OK){
          message("Không tạo được Opus encoder");
          break;
        }
        opus_encoder_ctl(encoder,OPUS_SET_COMPLEXITY(0));
        opus_encoder_ctl(encoder,OPUS_SET_BITRATE(16000));
        if(!send(listen("start"))){
          message("Không gửi được listen/start");
          break;
        }
        message("Đang gửi giọng nói từ MIC; chờ phản hồi thật");
        int16_t frame[960];
        unsigned char packet[1276];
        bool failed=false;
        for(int pos=0;pos<audio_count&&!cancelled;pos+=960){
          memset(frame,0,sizeof(frame));
          memcpy(frame,audio+pos,std::min(960,audio_count-pos)*2);
          int n=opus_encode(encoder,frame,960,packet,sizeof(packet));
          if(n<=0||!connected||esp_websocket_client_send_bin(ws,(char*)packet,n,pdMS_TO_TICKS(1500))<0){
            failed=true;
            break;
          }
          {
            Lock l;
            sent++;
          }
          vTaskDelay(pdMS_TO_TICKS(60));
        }
        send(listen("stop"));
        if(failed){
          message("Gửi âm thanh thất bại; không xác nhận nhận diện");
          break;
        }
        for(int t=0;t<600&&connected&&!cancelled&&!tts_done;t++)vTaskDelay(pdMS_TO_TICKS(100));
        {
          Lock l;
          ok=!stt.empty()||!answer.empty();
          state=ok?"Đã nhận STT thật; xem văn bản máy chủ":"Hết thời gian chờ STT; chưa xác nhận nhận diện";
        }
      }
      while(false);
      if(encoder){
        opus_encoder_destroy(encoder);
        encoder=nullptr;
      }
      if(ws){
        esp_websocket_client_stop(ws);
        esp_websocket_client_destroy(ws);
        ws=nullptr;
      }
      connected=false;
      speaker_tts(false);
      if(cancelled||sent>0)break; // never replay a submitted utterance after ambiguous disconnect
      if(!ok&&attempt<2){
        message("Mất kết nối/lượt thử lỗi; đang kết nối lại");
        vTaskDelay(pdMS_TO_TICKS(2000));
      }
    }
    heap_caps_free(audio);
    audio=nullptr;
    busy=false;
    log_event(ok?"AI test: máy chủ trả văn bản STT thực; không điều khiển motor":"AI test kết thúc; xem trạng thái Dashboard, không giả lập kết quả");
    return;
  }
  void worker(void*){
    for(;;){ulTaskNotifyTake(pdTRUE,portMAX_DELAY);run_session();}
  }
  void provision_worker(void*){
    Settings saved("teo_ai_test");
    std::string device=saved.GetString("device"),client=saved.GetString("client");
    if(device.empty()){
      uint8_t mac[6];
      esp_read_mac(mac,ESP_MAC_WIFI_STA);
      char b[18];
      snprintf(b,sizeof(b),"%02x:%02x:%02x:%02x:%02x:%02x",mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);
      device=b;
    }
    if(client.empty()){
      char b[40];
      snprintf(b,sizeof(b),"%08lx-%04lx-4%03lx-8%03lx-%08lx%04lx",(unsigned long)esp_random(),(unsigned long)(esp_random()&65535),(unsigned long)(esp_random()&4095),(unsigned long)(esp_random()&4095),(unsigned long)esp_random(),(unsigned long)(esp_random()&65535));
      client=b;
    }
    auto*o=cJSON_CreateObject();
    cJSON_AddNumberToObject(o,"version",2);
    cJSON_AddStringToObject(o,"language","vi-VN");
    cJSON_AddStringToObject(o,"mac_address",device.c_str());
    cJSON_AddStringToObject(o,"uuid",client.c_str());
    cJSON_AddStringToObject(o,"chip_model_name","esp32s3");
    cJSON_AddNumberToObject(o,"flash_size",16777216);
    auto*app=cJSON_AddObjectToObject(o,"application");
    cJSON_AddStringToObject(app,"name","teo-robot-n16r8");
    cJSON_AddStringToObject(app,"version","0.4.0.6");
    auto*board=cJSON_AddObjectToObject(o,"board");
    cJSON_AddStringToObject(board,"type","teo-s3-n16r8");
    cJSON_AddStringToObject(board,"name","teo-s3-n16r8");
    char*p=cJSON_PrintUnformatted(o);
    std::string body=p?p:"{}";
    cJSON_free(p);
    cJSON_Delete(o);
    std::string headers="Device-Id: "+device+"\r\nClient-Id: "+client+"\r\nActivation-Version: 1\r\nAccept-Language: vi-VN\r\n";
    int status=0;
    std::string response;
    bool ok=secure_json(discovery_url,response,status,32768,body,headers);
    if(ok&&status==200){
      auto*j=cJSON_Parse(response.c_str());
      auto*a=cJSON_GetObjectItem(j,"activation");
      auto*w=cJSON_GetObjectItem(j,"websocket");
      std::string challenge=value(a,"challenge");
      std::string url=value(w,"url"),token=value(w,"token");
      {
        Lock l;
        activation=value(a,"message")+"\n"+value(a,"code");
      }
      nvs_handle_t h=0;
      esp_err_t e=nvs_open("teo_ai_test",NVS_READWRITE,&h);
      if(e==ESP_OK){
        e=nvs_set_str(h,"device",device.c_str());
        if(e==ESP_OK)e=nvs_set_str(h,"client",client.c_str());
        if(e==ESP_OK)e=nvs_set_str(h,"ota",discovery_url.c_str());
        if(url.rfind("wss://",0)==0&&safe(url,512)&&safe(token,512)&&url.find_first_of("?#@")==std::string::npos){
          if(e==ESP_OK)e=nvs_set_str(h,"url",url.c_str());
          if(e==ESP_OK&&!token.empty())e=nvs_set_str(h,"token",token.c_str());
        }
        if(e==ESP_OK)e=nvs_commit(h);
        nvs_close(h);
      }
      message(e!=ESP_OK?"Không lưu được cấu hình cấp phát":!url.empty()?"Máy chủ đã cấp cấu hình WebSocket; nếu có mã ghép, nhập trong tài khoản Tiểu Trí rồi lấy lại cấu hình":"Máy chủ chưa cấp WebSocket; xem mã ghép hoặc xác nhận board được máy chủ hỗ trợ");
      cJSON_Delete(j);
      if(e==ESP_OK&&!challenge.empty()){
        // Activation-Version1: upstream Ota::GetActivationPayload sends {} without factory eFuse serial/HMAC.
        std::string activate=discovery_url+(discovery_url.back()=='/'?"activate":"/activate");
        for(int tries=0;tries<30;tries++){
          message("Chờ ghép mã trong tài khoản Tiểu Trí; đang kiểm tra kích hoạt HTTPS");
          vTaskDelay(pdMS_TO_TICKS(4000));
          std::string ack;int code=0;
          if(!secure_json(activate,ack,code,8192,"{}",headers))break;
          if(code==202)continue;
          if(code!=200){message("Kích hoạt trả HTTP "+std::to_string(code));break;}
          std::string updated;int update_status=0;
          if(secure_json(discovery_url,updated,update_status,32768,body,headers)&&update_status==200){
            auto*obj=cJSON_Parse(updated.c_str());auto*web=cJSON_GetObjectItem(obj,"websocket");
            auto endpoint=value(web,"url"),secret=value(web,"token");
            if(endpoint.rfind("wss://",0)==0&&safe(endpoint,512)&&safe(secret,512)&&endpoint.find_first_of("?#@") == std::string::npos){
              Settings write("teo_ai_test",true);write.SetString("url",endpoint);write.SetString("token",secret);
              message("Máy chủ xác nhận kích hoạt và cấp cấu hình WSS; sẵn sàng thử giọng nói");
            }else message("Kích hoạt HTTP200 nhưng chưa có WSS; máy chủ chỉ MQTT chưa được hỗ trợ trong luồng này");
            cJSON_Delete(obj);
          }
          break;
        }
      }
    }
    else message("Cấp phát HTTPS thất bại: HTTP "+std::to_string(status)+"; kiểm tra giờ/DNS/gateway và log TLS");
    busy=false;
    vTaskDelete(nullptr);
  }
}
void xiaozhi_reserve_stack(){
  if(reserved_stack)return;
  reserved_stack=(StackType_t*)heap_caps_malloc(32768,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
  reserved_control=(StaticTask_t*)heap_caps_malloc(sizeof(StaticTask_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
  if(!reserved_stack||!reserved_control){heap_caps_free(reserved_stack);heap_caps_free(reserved_control);reserved_stack=nullptr;reserved_control=nullptr;}
  log_event(reserved_stack?"AI stack32KB reserved before Wi-Fi; internal RAM, persistent task":"AI early stack reserve failed; voice unavailable, no fake connecting state");
}
void xiaozhi_test_init(){
  mutex=xSemaphoreCreateMutex();
  if(reserved_stack&&reserved_control)ai_task=xTaskCreateStatic(worker,"xiaozhi_voice",32768,nullptr,3,reserved_stack,reserved_control);
  if(!ai_task)message("Không tạo được task AI đã dành sẵn; kiểm tra log khởi động");
}
cJSON*xiaozhi_test_status(){
  Lock l;
  auto*o=cJSON_CreateObject();
  cJSON_AddBoolToObject(o,"busy",busy);
  cJSON_AddBoolToObject(o,"task_ready",ai_task!=nullptr);
  cJSON_AddNumberToObject(o,"stack_watermark",ai_task?uxTaskGetStackHighWaterMark(ai_task):0);
  cJSON_AddNumberToObject(o,"tls_error",last_tls.load());
  cJSON_AddNumberToObject(o,"http_status",last_http.load());
  cJSON_AddNumberToObject(o,"socket_errno",last_errno.load());
  cJSON_AddNumberToObject(o,"internal_free",heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  cJSON_AddNumberToObject(o,"internal_largest",heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
  cJSON_AddNumberToObject(o,"psram_free",heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  cJSON_AddNumberToObject(o,"psram_largest",heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM));
  cJSON_AddBoolToObject(o,"connected",connected);
  cJSON_AddBoolToObject(o,"hello",hello);
  cJSON_AddStringToObject(o,"state",state.c_str());
  cJSON_AddStringToObject(o,"stt",stt.c_str());
  cJSON_AddStringToObject(o,"answer",answer.c_str());
  cJSON_AddStringToObject(o,"activation",activation.c_str());
  cJSON_AddNumberToObject(o,"sent_frames",sent);
  cJSON_AddNumberToObject(o,"received_messages",received);
  Settings saved("teo_ai_test"),legacy("websocket");
  cJSON_AddBoolToObject(o,"configured",!saved.GetString("url",legacy.GetString("url")).empty());
  return o;
}
bool xiaozhi_test_config(cJSON*o,std::string&msg){
  if(busy){
    msg="AI đang chạy; chờ kết thúc";
    return false;
  }
  std::string url=value(o,"url"),token=value(o,"token"),device=value(o,"device"),client=value(o,"client");
  if(url.rfind("wss://",0)!=0||url.find_first_of("?#@")!=std::string::npos||!safe(url,512)||!safe(token,512)||!safe(device,80)||!safe(client,80)){
    msg="Cần endpoint wss://; không chấp nhận CR/LF hoặc userinfo";
    return false;
  }
  nvs_handle_t h=0;
  esp_err_t e=nvs_open("teo_ai_test",NVS_READWRITE,&h);
  if(e!=ESP_OK){
    msg="Không mở được NVS cấu hình AI";
    return false;
  }
  e=nvs_set_str(h,"url",url.c_str());
  if(e==ESP_OK&&!token.empty())e=nvs_set_str(h,"token",token.c_str());
  if(e==ESP_OK&&!device.empty())e=nvs_set_str(h,"device",device.c_str());
  if(e==ESP_OK&&!client.empty())e=nvs_set_str(h,"client",client.c_str());
  if(e==ESP_OK)e=nvs_commit(h);
  nvs_close(h);
  if(e!=ESP_OK){
    msg="Lưu NVS AI thất bại";
    return false;
  }
  msg="Đã lưu cấu hình thử riêng; không xóa tài khoản/device của app hoặc namespace Xiaozhi cũ";
  return true;
}
bool xiaozhi_test_run(const int16_t*pcm,int n,std::string&msg){
  if(busy.exchange(true)){
    msg="AI đang thử";
    return false;
  }
  Settings saved("teo_ai_test"),legacy("websocket");
  auto url=saved.GetString("url",legacy.GetString("url"));
  if(url.rfind("wss://",0)!=0||n<16000){
    busy=false;
    msg="Cần cấu hình WSS và ghi WAV ít nhất 1 giây trước";message(msg);
    return false;
  }
  audio=(int16_t*)heap_caps_malloc(n*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  if(!audio){
    busy=false;
    msg="Thiếu PSRAM để sao chép bản ghi";message(msg);
    return false;
  }
  memcpy(audio,pcm,n*2);
  audio_count=n;
  cancelled=false;last_tls=last_http=last_errno=0;
  {
    Lock l;
    stt.clear();
    answer.clear();
    sent=received=0;
    state="Đang kết nối Xiaozhi WSS";
  }
  if(!ai_task){
    heap_caps_free(audio);audio=nullptr;busy=false;
    msg="Task AI chưa sẵn sàng: không dành được stack lúc boot";message(msg);return false;
  }
  xTaskNotifyGive(ai_task);
  msg="Đã bắt đầu thử bản ghi INMP441; chờ kết quả máy chủ";
  return true;
}
bool xiaozhi_discover(cJSON*o,std::string&msg){
  if(busy.exchange(true)){
    msg="AI đang bận";
    return false;
  }
  Settings saved("teo_ai_test");
  std::string url=value(o,"ota");
  if(url.empty())url=saved.GetString("ota","https://api.tenclass.net/xiaozhi/ota/");
  if(!teo_ota::https(url)){
    busy=false;
    msg="Cần endpoint cấp phát HTTPS";
    return false;
  }
  discovery_url=url;
  message("Đang yêu cầu cấu hình/mã kích hoạt từ máy chủ Xiaozhi");
  if(xTaskCreate(provision_worker,"ai_provision",8192,nullptr,2,nullptr)!=pdPASS){
    busy=false;
    msg="Không tạo được task cấp phát: thiếu RAM nội";message(msg);
    return false;
  }
  msg="Đang lấy cấu hình; không tự xóa tài khoản hoặc nạp firmware của máy chủ";
  return true;
}

bool xiaozhi_busy(){return busy.load();}
void xiaozhi_cancel(){cancelled=true;speaker_tts(false);}
