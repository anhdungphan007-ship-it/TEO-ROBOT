#include "auto_ota.hpp"
#include "ota_policy.hpp"
#include "secure_http.hpp"
#include "vehicle_service.hpp"
#include "teo.hpp"
#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_heap_caps.h"
#include "esp_flash.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "mbedtls/pk.h"
#include "mbedtls/sha256.h"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <ctime>
namespace {
  SemaphoreHandle_t mutex;
  std::atomic<bool> check_requested{
    false 
  }
  ,install_requested{
    false 
  }
  ,manual_update{
    false 
  }
  ,enabled{
    false 
  }
  ,trusted_ups{
    false 
  }
  ,working{
    false 
  }
  ;
  std::atomic<int> percent{
    0 
  }
  ;
  std::atomic<int64_t> power_until{
    0 
  }
  ;
  std::string channel="stable",distribution=teo_ota::repository,proxy,state="Chưa kiểm tra",candidate_json,available,blocked;
  int64_t last_check=0;
  extern const unsigned char key_start[] asm("_binary_ota_public_pem_start");
  extern const unsigned char key_end[] asm("_binary_ota_public_pem_end");
  struct Lock{
    Lock(){
      xSemaphoreTake(mutex,portMAX_DELAY);
    }
    ~Lock(){
      xSemaphoreGive(mutex);
    }
  }
  ;
  std::string value(cJSON*o,const char*k){
    auto*v=cJSON_GetObjectItem(o,k);
    return cJSON_IsString(v)?v->valuestring:"";
  }
  void message(const std::string&s){
    Lock l;
    state=s;
  }
  bool hex(const std::string&s,unsigned char*out,size_t n){
    if(s.size()!=n*2)return false;
    for(size_t i=0;i<n;i++){
      auto d=[](char c){
        return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;
      }
      ;
      int a=d(s[i*2]),b=d(s[i*2+1]);
      if(a<0||b<0)return false;
      out[i]=(a<<4)|b;
    }
    return true;
  }
  bool verify(const std::string&payload,const std::string&signature){
    unsigned char digest[32],sig[256];
    if(!hex(signature,sig,256))return false;
    mbedtls_sha256((const unsigned char*)payload.data(),payload.size(),digest,0);
    mbedtls_pk_context key;
    mbedtls_pk_init(&key);
    int e=mbedtls_pk_parse_public_key(&key,key_start,key_end-key_start);
    if(!e)e=mbedtls_pk_verify(&key,MBEDTLS_MD_SHA256,digest,32,sig,256);
    mbedtls_pk_free(&key);
    return e==0;
  }
  std::string canonical(cJSON*o){
    std::string s="teo-ota-v2";
    for(auto k:{
      "repository","release","version","channel","board","hardware","partition_sha256","size","sha256","url","deploy","flash_bytes","psram_bytes","project","min_bootloader" 
    }
    ){
      std::string v;
      if(!strcmp(k,"size")||!strcmp(k,"flash_bytes")||!strcmp(k,"psram_bytes")){
        auto*n=cJSON_GetObjectItem(o,k);
        if(!cJSON_IsNumber(n)||n->valuedouble!=n->valueint||n->valueint<1024||n->valueint>0x1000000)return "";
        v=std::to_string(n->valueint);
      }
      else if(!strcmp(k,"deploy")){
        auto*b=cJSON_GetObjectItem(o,k);
        if(!cJSON_IsBool(b))return "";
        v=cJSON_IsTrue(b)?"true":"false";
      }
      else v=value(o,k);
      if(!teo_ota::field(v))return "";
      s+="|"+v;
    }
    return s;
  }
  bool manifest(cJSON*o,const std::string&expected_channel,const std::string&tag){
    auto*n=cJSON_GetObjectItem(o,"schema");
    if(!cJSON_IsNumber(n)||n->valuedouble!=2)return false;
    auto payload=canonical(o);
    if(payload.empty()||!verify(payload,value(o,"signature_v2")))return false;
    if(value(o,"repository")!=teo_ota::repository||value(o,"board")!="esp32s3-n16r8"||value(o,"hardware")!=teo_ota::hardware||value(o,"partition_sha256")!=teo_ota::partitions)return false;
    if(value(o,"project")!="teo-robot-n16r8"||value(o,"min_bootloader")!="teo-16mb-rollback-v1")return false;
    auto*f=cJSON_GetObjectItem(o,"flash_bytes"),*ram=cJSON_GetObjectItem(o,"psram_bytes"),*sz=cJSON_GetObjectItem(o,"size");
    if(!cJSON_IsNumber(f)||f->valueint!=0x1000000||!cJSON_IsNumber(ram)||ram->valueint!=0x800000||!cJSON_IsNumber(sz)||sz->valueint>0x600000)return false;
    if(value(o,"channel")!=expected_channel||!cJSON_IsTrue(cJSON_GetObjectItem(o,"deploy"))||value(o,"release")!=tag)return false;
    if(!teo_ota::newer(tag,teo_ota::release)||!teo_ota::https(value(o,"url")))return false;
    unsigned char hash[32];
    if(!hex(value(o,"sha256"),hash,32))return false;
    std::string v=value(o,"version");
    if(v.empty()||v.size()>31||v.find_first_not_of("0123456789.")!=std::string::npos)return false;
    return true;
  }
  bool discover(){
    std::string repo,base,ch,block;
    {
      Lock l;
      repo=distribution;
      base=proxy;
      ch=channel;
      block=blocked;
      available.clear();
      candidate_json.clear();
    }
    for(int page=1;page<=10;page++){
      std::string body;
      int code=0;
      std::string auth=base.empty()?"":"X-TEO-OTA-Key: "+load_data("ota_feed_key")+"\r\n";
      std::string url=base.empty()?"https://api.github.com/repos/"+repo+"/releases?per_page=10&page="+std::to_string(page):base+"/releases?page="+std::to_string(page);
      if(!secure_json(url,body,code,262144,"",auth)||code!=200){
        message(code==404||code==401||code==403?"Nguồn Private/chưa cấp quyền hoặc giới hạn API; cần repo phân phối Public hoặc relay HTTPS. Không có PAT trong ESP32":"Không lấy được GitHub Releases; kiểm tra Wi-Fi/Internet/NTP/HTTPS");
        return false;
      }
      auto*a=cJSON_ParseWithLength(body.data(),body.size());
      if(!cJSON_IsArray(a)){
        cJSON_Delete(a);
        message("Release index không hợp lệ");
        return false;
      }
      std::string best,chosen;
      int count=cJSON_GetArraySize(a);
      cJSON*r;
      cJSON_ArrayForEach(r,a){
        if(cJSON_IsTrue(cJSON_GetObjectItem(r,"draft"))||value(r,"published_at").empty())continue;
        bool testing=cJSON_IsTrue(cJSON_GetObjectItem(r,"prerelease"));
        if((ch=="stable"&&testing)||(ch=="testing"&&!testing))continue;
        std::string tag=value(r,"tag_name");
        if(tag.size()&&tag[0]=='v')tag.erase(0,1);
        if((!block.empty()&&!teo_ota::newer(tag,block))||!teo_ota::newer(tag,teo_ota::release)||(best.size()&&!teo_ota::newer(tag,best)))continue;
        auto*assets=cJSON_GetObjectItem(r,"assets");
        cJSON*asset;
        std::string url_manifest;
        cJSON_ArrayForEach(asset,assets)if(value(asset,"name")=="manifest.json")url_manifest=value(asset,"browser_download_url");
        if(!teo_ota::https(url_manifest))continue;
        std::string text;
        int status=0;
        if(!secure_json(url_manifest,text,status,8192,"",url_manifest.rfind(base+"/",0)==0?auth:"")||status!=200)continue;
        auto*m=cJSON_ParseWithLength(text.data(),text.size());
        bool valid=manifest(m,ch,tag);
        cJSON_Delete(m);
        if(valid){
          best=tag;
          chosen=text;
        }
      }
      cJSON_Delete(a);
      if(!best.empty()){
        Lock l;
        available=best;
        candidate_json=chosen;
        state="Có bản mới đã ký và cho phép triển khai: "+best;
        return true;
      }
      if(count<10)break;
    }
    message("Không có bản mới hợp lệ trên kênh đã chọn");
    return false;
  }
  bool supply(){
    return trusted_ups.load()||power_until.load()>esp_timer_get_time()/1000;
  }
  bool install(){
    std::string data,ch,tag;
    {
      Lock l;
      data=candidate_json;
      ch=channel;
      tag=available;
    }
    auto*m=cJSON_Parse(data.c_str());
    if(!manifest(m,ch,tag)||!auto_ota_layout_ok()){
      cJSON_Delete(m);
      message("Manifest/chữ ký/phiên bản/phân vùng không tương thích");
      return false;
    }
    esp_ota_img_states_t running_state;
    if(esp_ota_get_state_partition(esp_ota_get_running_partition(),&running_state)==ESP_OK&&running_state==ESP_OTA_IMG_PENDING_VERIFY){
      cJSON_Delete(m);
      message("Chờ tự kiểm tra khởi động trước khi cài tiếp");
      return false;
    }
    if(!supply()){
      cJSON_Delete(m);
      message("Chưa xác minh nguồn: cần xác nhận nguồn ổn định trong phiên này (hiệu lực 15 phút)");
      return false;
    }
    if(!vehicle_acquire_safe_ota()){
      cJSON_Delete(m);
      message("Chỉ cập nhật khi motor đã khóa và robot dừng");
      return false;
    }
    struct Gate{
      bool reboot=false;
      ~Gate(){
        if(!reboot)vehicle_end_ota();
      }
    }
    gate;
    int size=cJSON_GetObjectItem(m,"size")->valueint;
    std::string url=value(m,"url"),sha=value(m,"sha256"),version=value(m,"version");
    auto*image=(unsigned char*)heap_caps_malloc(size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!image){
      cJSON_Delete(m);
      message("Không đủ PSRAM kiểm chứng toàn bộ firmware trước khi ghi");
      return false;
    }
    percent=1;
    message("Đang tải firmware HTTPS; motor khóa");
    std::string base;
    {
      Lock l;
      base=proxy;
    }
    std::string auth;
    std::string prefix="https://github.com/"+std::string(teo_ota::repository)+"/releases/download/v"+tag+"/";
    if(!base.empty()&&url.rfind(prefix,0)==0){
      url=base+"/assets/v"+tag+"/"+url.substr(prefix.size());
      auth="X-TEO-OTA-Key: "+load_data("ota_feed_key")+"\r\n";
    }
    bool ok=secure_binary(url,image,size,[size](size_t n){
      percent=std::min(70,int(n*70/size)); 
    }
    ,auth);
    unsigned char expected[32],digest[32];
    hex(sha,expected,32);
    mbedtls_sha256(image,size,digest,0);
    esp_image_header_t ih{
    }
    ;
    esp_app_desc_t app{
    }
    ;
    if(size>=int(sizeof(ih)+8+sizeof(app))){
      memcpy(&ih,image,sizeof(ih));
      memcpy(&app,image+sizeof(ih)+8,sizeof(app));
    }
    auto*p=esp_ota_get_next_update_partition(nullptr);
    ok=ok&&supply()&&memcmp(expected,digest,32)==0&&ih.magic==ESP_IMAGE_HEADER_MAGIC&&ih.chip_id==ESP_CHIP_ID_ESP32S3&&app.magic_word==ESP_APP_DESC_MAGIC_WORD&&strncmp(app.project_name,"teo-robot-n16r8",sizeof(app.project_name))==0&&strncmp(app.version,version.c_str(),sizeof(app.version))==0&&p&&p->size>=size;
    if(!ok){
      heap_caps_free(image);
      cJSON_Delete(m);
      percent=0;
      message("Hủy trước khi ghi: tải/SHA256/image/phần cứng/nguồn không đạt");
      return false;
    }
    percent=75;
    message("Đã kiểm chữ ký, SHA và image; đang ghi slot OTA ứng dụng");
    esp_ota_handle_t handle=0;
    esp_err_t e=esp_ota_begin(p,size,&handle);
    for(int offset=0;e==ESP_OK&&offset<size;offset+=4096){
      if(!supply()){
        e=ESP_FAIL;
        break;
      }
      int n=std::min(4096,size-offset);
      e=esp_ota_write(handle,image+offset,n);
      percent=75+(offset+n)*24/size;
      vTaskDelay(1);
    }
    heap_caps_free(image);
    cJSON_Delete(m);
    if(e!=ESP_OK){
      if(handle)esp_ota_abort(handle);
      message("OTA ghi lỗi/nguồn hết xác nhận; giữ bản hiện tại");
      return false;
    }
    e=esp_ota_end(handle);
    if(e==ESP_OK){
      if(!save_data("ota_pending",tag))e=ESP_FAIL;
    }
    if(e==ESP_OK)e=esp_ota_set_boot_partition(p);
    if(e!=ESP_OK){
      message("Không chọn được slot OTA hoặc không lưu được trạng thái; chưa khởi động lại");
      return false;
    }
    percent=100;
    gate.reboot=true;
    message("OTA thành công; khởi động lại và kiểm tra hệ thống 60 giây");
    vTaskDelay(pdMS_TO_TICKS(1500));
    esp_restart();
    return true;
  }
  void task(void*){
    int64_t next=0;
    for(;;){
      int64_t now=esp_timer_get_time()/1000;
      if(network_sta_connected()&&time(nullptr)>=1704067200&&now>65000&&(now>=next||check_requested.exchange(false))){
        working=true;
        percent=0;
        bool found=discover();
        {
          Lock l;
          last_check=now;
        }
        next=now+1800000;
        bool want=install_requested.exchange(false)||enabled.load();
        if(found&&want)install();
        working=false;
      }
      else if(install_requested.exchange(false)){
        working=true;
        install();
        working=false;
      }
      vTaskDelay(pdMS_TO_TICKS(1000));
    }
  }
}
bool auto_ota_layout_ok(){
  struct P{
    const char*n;
    uint32_t address,size;
    esp_partition_type_t type;
    esp_partition_subtype_t subtype;
  }
  ;
  P checks[]={
    {
      "nvs",0x9000,0x6000,ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_NVS 
    }
    ,{
      "otadata",0xf000,0x2000,ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_OTA 
    }
    ,{
      "ota_0",0x20000,0x600000,ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_0 
    }
    ,{
      "ota_1",0x620000,0x600000,ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_1 
    }
    ,{
      "robot_data",0xc20000,0x3e0000,ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_NVS 
    }
  }
  ;
  for(auto&c:checks){
    auto*p=esp_partition_find_first(c.type,c.subtype,c.n);
    if(!p||p->address!=c.address||p->size!=c.size)return false;
  }
  uint32_t flash=0;
  return esp_flash_get_size(nullptr,&flash)==ESP_OK&&flash>=0x1000000&&esp_psram_is_initialized()&&esp_psram_get_size()>=0x800000;
}
void auto_ota_start(){
  mutex=xSemaphoreCreateMutex();
  auto*o=cJSON_Parse(load_data("auto_ota","{}").c_str());
  enabled=cJSON_IsTrue(cJSON_GetObjectItem(o,"enabled"));
  trusted_ups=cJSON_IsTrue(cJSON_GetObjectItem(o,"trusted_ups"));
  if(value(o,"channel")=="testing")channel="testing";
  if(!value(o,"distribution").empty())distribution=value(o,"distribution");
  proxy=value(o,"proxy");
  cJSON_Delete(o);
  blocked=load_data("ota_blocked");
  auto pending=load_data("ota_pending");
  if(!pending.empty()&&pending!=teo_ota::release){
    if(blocked.empty()||teo_ota::newer(pending,blocked))blocked=pending;
    save_data("ota_blocked",blocked);
    save_data("ota_pending","");
  }
  if(xTaskCreate(task,"auto_ota",12288,nullptr,2,nullptr)!=pdPASS)message("Không tạo được task Auto OTA");
}
cJSON*auto_ota_status(){
  Lock l;
  auto*o=cJSON_CreateObject();
  cJSON_AddStringToObject(o,"release",teo_ota::release);
  cJSON_AddStringToObject(o,"image_version",teo_ota::image);
  cJSON_AddBoolToObject(o,"enabled",enabled.load());
  cJSON_AddBoolToObject(o,"trusted_ups",trusted_ups.load());
  cJSON_AddBoolToObject(o,"busy",working.load()||manual_update.load());
  cJSON_AddStringToObject(o,"channel",channel.c_str());
  cJSON_AddStringToObject(o,"distribution",distribution.c_str());
  cJSON_AddStringToObject(o,"proxy",proxy.c_str());
  cJSON_AddStringToObject(o,"state",state.c_str());
  cJSON_AddStringToObject(o,"available",available.c_str());
  cJSON_AddNumberToObject(o,"progress",percent.load());
  cJSON_AddNumberToObject(o,"last_check_ms",last_check);
  cJSON_AddBoolToObject(o,"layout_ok",auto_ota_layout_ok());
  cJSON_AddBoolToObject(o,"power_confirmed",supply());
  cJSON_AddStringToObject(o,"power_sensor","not_installed_manual_confirmation_required");
  return o;
}
bool auto_ota_control(cJSON*o,std::string&msg){
  auto a=value(o,"action");
  if(a=="ota_check"){
    check_requested=true;
    msg="Đã yêu cầu kiểm tra GitHub; cần STA Internet và NTP";
    return true;
  }
  if(a=="ota_install"){
    if(!supply()){
      msg="Cần xác nhận nguồn ổn định";
      return false;
    }
    if(working){
      msg="OTA đang bận";
      return false;
    }
    install_requested=true;
    msg="Đã yêu cầu cài bản đã xác minh; vẫn kiểm tra motor khóa/nguồn trước ghi";
    return true;
  }
  if(a=="ota_config"){
    if(working){
      msg="Đang kiểm tra/cập nhật; chờ hoàn tất";
      return false;
    }
    std::string ch=value(o,"channel"),repo=value(o,"distribution"),base=value(o,"proxy"),key=value(o,"relay_key");
    if(key.size()>256||key.find_first_of("\r\n")!=std::string::npos){
      msg="Khóa relay không hợp lệ";
      return false;
    }
    if(ch!="stable"&&ch!="testing"){
      msg="Kênh không hợp lệ";
      return false;
    }
    if(repo.empty())repo=teo_ota::repository;
    if(repo.find('/')==std::string::npos||repo.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_/.")!=std::string::npos||repo.size()>120||(!base.empty()&&(!teo_ota::https(base)||base.find('?')!=std::string::npos))){
      msg="Repo/relay HTTPS không hợp lệ";
      return false;
    }
    auto*saved=cJSON_CreateObject();
    bool on=cJSON_IsTrue(cJSON_GetObjectItem(o,"enabled"));
    bool ups=cJSON_IsTrue(cJSON_GetObjectItem(o,"trusted_ups"));
    cJSON_AddBoolToObject(saved,"enabled",on);
    cJSON_AddBoolToObject(saved,"trusted_ups",ups);
    cJSON_AddStringToObject(saved,"channel",ch.c_str());
    cJSON_AddStringToObject(saved,"distribution",repo.c_str());
    cJSON_AddStringToObject(saved,"proxy",base.c_str());
    char*p=cJSON_PrintUnformatted(saved);
    bool ok=p&&save_data("auto_ota",p);
    cJSON_free(p);
    cJSON_Delete(saved);
    if(!ok||(!key.empty()&&!save_data("ota_feed_key",key))){
      msg="Lưu cấu hình OTA thất bại";
      return false;
    }
    {
      Lock l;
      channel=ch;
      distribution=repo;
      proxy=base;
      candidate_json.clear();
      available.clear();
    }
    enabled=on;
    trusted_ups=ups;
    check_requested=true;
    if(cJSON_IsTrue(cJSON_GetObjectItem(o,"power_confirmed")))power_until=esp_timer_get_time()/1000+900000;
    else power_until=0;
    msg=on?"Auto OTA đã bật; chỉ tự cài khi motor khóa và xác nhận nguồn còn hiệu lực":"Auto OTA đã tắt";
    return true;
  }
  return false;
}
int auto_ota_progress(){
  return percent.load();
}
std::string auto_ota_display(){
  Lock l;
  return (working||manual_update)?"OTA "+std::to_string(percent.load())+"%":"";
}
void auto_ota_boot_valid(){
  save_data("ota_pending","");
}
void auto_ota_manual_progress(int value){
  manual_update=value>=0;
  if(value>=0)percent=value;
  else percent=0;
}

bool auto_ota_power_confirmed(){return supply();}
