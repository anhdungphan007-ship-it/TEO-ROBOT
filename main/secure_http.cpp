#include "secure_http.hpp"
#include "ota_policy.hpp"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_timer.h"
#include "teo.hpp"
#include <algorithm>
#include <ctime>
#include "esp_log.h"
#include "esp_tls.h"
#include "esp_heap_caps.h"
#include <strings.h>
namespace {
  struct Connection{
    esp_http_client_handle_t h=nullptr;
    std::string location;
    ~Connection(){
      if(h){
        esp_http_client_close(h);
        esp_http_client_cleanup(h);
      }
    }
  }
  ;
  esp_err_t event(esp_http_client_event_t*e){
    if(e->event_id==HTTP_EVENT_ON_HEADER&&e->header_key&&e->header_value&&!strcasecmp(e->header_key,"Location")){
      auto*t=(Connection*)e->user_data;
      t->location=e->header_value;
    }
    return ESP_OK;
  }
  Connection* open(std::string url,int&status,const std::string&post,const std::string&headers){
    if(time(nullptr)<1704067200){log_event("HTTPS blocked: clock invalid; NTP UDP123/DNS cần kiểm tra, có thể đồng bộ giờ trình duyệt có xác thực");return nullptr;}
    std::string origin=url.substr(0,url.find('/',8));
    for(int redirects=0;redirects<5;redirects++){
      if(!teo_ota::https(url))return nullptr;
      esp_http_client_config_t c{
      }
      ;
      c.url=url.c_str();
      c.crt_bundle_attach=esp_crt_bundle_attach;
      c.timeout_ms=10000;
      c.disable_auto_redirect=true;
      c.buffer_size=4096;
      c.buffer_size_tx=8192;
      c.user_agent="TEO-ROBOT/0.4.0-test.6";
      auto*t=new Connection;
      c.user_data=t;
      c.event_handler=event;
      auto h=esp_http_client_init(&c);
      t->h=h;
      if(!h){
        delete t;
        return nullptr;
      }
      esp_http_client_set_header(h,"Accept",post.empty()?"application/vnd.github+json":"application/json");
      for(size_t b=0,e;b<headers.size()&&url.substr(0,url.find('/',8))==origin;b=e+2){
        e=headers.find("\r\n",b);
        if(e==std::string::npos)break;
        auto colon=headers.find(':',b);
        if(colon<e){
          auto k=headers.substr(b,colon-b),v=headers.substr(colon+1,e-colon-1);
          esp_http_client_set_header(h,k.c_str(),v.c_str());
        }
      }
      if(!post.empty()){
        esp_http_client_set_method(h,HTTP_METHOD_POST);
        esp_http_client_set_header(h,"Content-Type","application/json");
      }
      auto err=esp_http_client_open(h,post.size());
      if(err!=ESP_OK){
        int tls_code=0,tls_flags=0; esp_http_client_get_and_clear_last_tls_error(h,&tls_code,&tls_flags);
        log_event("HTTPS open error="+std::string(esp_err_to_name(err))+" tls="+std::to_string(tls_code)+" verify="+std::to_string(tls_flags)+" errno="+std::to_string(esp_http_client_get_errno(h))+" internal_largest="+std::to_string(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL))+" psram_largest="+std::to_string(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)));
        delete t;
        return nullptr;
      }
      if(!post.empty()&&esp_http_client_write(h,post.data(),post.size())!=(int)post.size()){
        delete t;
        return nullptr;
      }
      auto len=esp_http_client_fetch_headers(h);
      if(len<0){
        log_event("HTTPS fetch headers failed="+std::to_string(len));
        delete t;
        return nullptr;
      }
      status=esp_http_client_get_status_code(h);
      network_note_https(true);
      log_event("HTTPS verified response status="+std::to_string(status));
      if(status>=300&&status<400&&post.empty()){
        std::string next=t->location;
        delete t;
        url=next;
        continue;
      }
      return t;
    }
    return nullptr;
  }
}
bool secure_json(const std::string&url,std::string&body,int&status,size_t limit,const std::string&post,const std::string&headers){
  body.clear();
  auto*t=open(url,status,post,headers);
  if(!t)return false;
  auto h=t->h;
  bool ok=true;
  int64_t deadline=esp_timer_get_time()+30000000;
  char buf[1024];
  for(;;){
    if(esp_timer_get_time()>deadline){
      ok=false;
      break;
    }
    int n=esp_http_client_read(h,buf,sizeof(buf));
    if(n<0){
      ok=false;
      break;
    }
    if(n==0)break;
    if(body.size()+n>limit){
      ok=false;
      break;
    }
    body.append(buf,n);
  }
  ok=ok&&esp_http_client_is_complete_data_received(h);
  delete t;
  return ok;
}
bool secure_binary(const std::string&url,unsigned char*data,size_t size,std::function<void(size_t)>progress,const std::string&headers){
  int status=0;
  auto*t=open(url,status,"",headers);
  if(!t)return false;
  auto h=t->h;
  bool ok=status==200;
  auto length=esp_http_client_get_content_length(h);
  if(length>0&&size_t(length)!=size)ok=false;
  size_t got=0;
  int64_t deadline=esp_timer_get_time()+180000000;
  while(ok&&got<size){
    if(esp_timer_get_time()>deadline){
      ok=false;
      break;
    }
    int n=esp_http_client_read(h,(char*)data+got,std::min(size-got,size_t(4096)));
    if(n<=0){
      ok=false;
      break;
    }
    got+=n;
    progress(got);
  }
  char extra;
  int n=ok?esp_http_client_read(h,&extra,1):0;
  ok=ok&&got==size&&n==0&&esp_http_client_is_complete_data_received(h);
  delete t;
  return ok;
}
