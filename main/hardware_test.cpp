#include "hardware_test.hpp"
#include "teo.hpp"
#include "xiaozhi_test.hpp"
#include "auto_ota.hpp"
#include "audio_pcm.hpp"
#include "speaker.hpp"
#include "text_layout.hpp"
#include "voice_vad.hpp"
#include "settings.h"
#include <sys/time.h>
#include <ctime>
#include "hardware_map.hpp"
#include "ota_policy.hpp"
#include "esp_flash.h"
#include "esp_psram.h"
#include "vehicle_service.hpp"
#include <atomic>
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <string>
namespace {
  constexpr int screen_pins[]={
    12,11,10,9,14 
  }
  ;
  constexpr int mic_pins[]={
    15,16,17 
  }
  ;
  static_assert(screen_pins[0]==12 && screen_pins[1]==11 && screen_pins[2]==10 && screen_pins[3]==9 && screen_pins[4]==14);
  static_assert(mic_pins[0]==15 && mic_pins[1]==16 && mic_pins[2]==17);
  SemaphoreHandle_t guard;
  spi_device_handle_t panel=nullptr;
  i2s_chan_handle_t rx=nullptr;
  esp_err_t display_error=ESP_ERR_INVALID_STATE, mic_error=ESP_ERR_INVALID_STATE;
  bool panel_ready=false,mic_ready=false,recording=false;
  uint32_t blocks=0,zero_blocks=0,read_errors=0;
  int rms=0,peak=0,raw_peak_left=0,raw_peak_right=0,record_samples=0;
  uint32_t samples=0,zero_samples=0,clipped=0;
  std::atomic<int> mic_channel{
    0 
  }
  ,mic_gain{
    8 
  }
  ;
  std::atomic<int> rotation{
    0 
  }
  ,xoff{
    0 
  }
  ,yoff{
    0 
  }
  ;
  int64_t last_audio=0,last_signal=0;
  int16_t* recording_data=nullptr;
  constexpr int record_capacity=16000*5;
  std::string expression="normal",pattern="face";
  bool dirty=true;
  uint16_t *canvas=nullptr,*previous=nullptr;
  bool force_flush=true;
  std::atomic<bool> auto_voice{false},mic_enabled{true},boot_voice{false};
  bool boot_voice_applied=false;
  int16_t *voice_pcm=nullptr;
  int voice_count=0;VoiceVad voice_vad;
  int64_t next_voice=0;
  int width(); int height(); bool rectangle(int,int,int,int,uint16_t); bool cmd(uint8_t,const uint8_t*,size_t); bool tx(bool,const void*,size_t);
  void voice_feed(const int16_t*pcm,int n,int level){
    if(!mic_enabled||!auto_voice||!voice_pcm||xiaozhi_busy()||speaker_active()||!network_sta_connected()||!auto_ota_display().empty()){
      voice_count=0;voice_vad.reset();return;
    }
    if(esp_timer_get_time()<next_voice)return;
    if(!voice_count&&level<180)return;
    int take=std::min(n,record_capacity-voice_count);
    memcpy(voice_pcm+voice_count,pcm,take*2);voice_count+=take;
    int decision=voice_vad.feed(take,level,false);
    if(decision){
      if(decision>0){std::string msg;vehicle_stop_all("auto_voice_locked");xiaozhi_test_run(voice_pcm,voice_count,msg);}
      voice_count=0;voice_vad.reset();next_voice=esp_timer_get_time()+1000000;
    }
  }
  void flush(){
    if(!canvas||!previous)return;
    for(int y=0;y<height();y++)for(int x=0;x<width();){
      int i=y*width()+x;if(!force_flush&&canvas[i]==previous[i]){x++;continue;}
      int n=1;while(n<32&&x+n<width()&&(force_flush||canvas[i+n]!=previous[i+n]))n++;
      uint16_t x1=x+xoff,x2=x1+n-1,y1=y+yoff;
      uint8_t a[]={uint8_t(x1>>8),uint8_t(x1),uint8_t(x2>>8),uint8_t(x2)};
      uint8_t b[]={uint8_t(y1>>8),uint8_t(y1),uint8_t(y1>>8),uint8_t(y1)};
      uint16_t pixels[32];for(int j=0;j<n;j++)pixels[j]=uint16_t((canvas[i+j]>>8)|(canvas[i+j]<<8));
      if(!cmd(0x2a,a,4)||!cmd(0x2b,b,4)||!cmd(0x2c,nullptr,0)||!tx(true,pixels,n*2))return;
      std::copy(canvas+i,canvas+i+n,previous+i);x+=n;
    }
    force_flush=false;
  }
  void unicode_line(int x,int y,const std::vector<uint32_t>&line,uint16_t color){
    for(auto cp:line){const FontGlyph*g=nullptr;for(auto&v:vn_font)if(v.cp==cp){g=&v;break;}
      if(!g){for(auto&v:vn_font)if(v.cp=='?'){g=&v;break;}}
      if(g)for(int yy=0;yy<15;yy++)for(int xx=0;xx<10;xx++)if(g->rows[yy]&(1<<xx))rectangle(x+xx,y+yy,1,1,color);
      x+=10;
    }
  }
  struct Lock{
    Lock(){
      xSemaphoreTake(guard,portMAX_DELAY);
    }
    ~Lock(){
      xSemaphoreGive(guard);
    }
  }
  ;
  bool tx(bool data,const void* bytes,size_t n){
    if(!panel)return false;
    gpio_set_level(GPIO_NUM_10,data);
    spi_transaction_t t{
    }
    ;
    t.length=n*8;
    t.tx_buffer=bytes;
    auto e=spi_device_polling_transmit(panel,&t);
    if(e!=ESP_OK){
      log_event("TFT SPI transmit error="+std::string(esp_err_to_name(e))+" bytes="+std::to_string(n)+" phase="+(data?"data":"command"));
      Lock l;
      display_error=e;
      panel_ready=false;
    }
    return e==ESP_OK;
  }
  bool cmd(uint8_t c,const uint8_t* d=nullptr,size_t n=0){
    return tx(false,&c,1)&&(!n||tx(true,d,n));
  }
  int width(){
    return rotation.load()%2?160:128;
  }
  int height(){
    return rotation.load()%2?128:160;
  }
  bool rectangle(int x,int y,int w,int h,uint16_t color){
    if(w<=0||h<=0||x<0||y<0||x>=width()||y>=height())return true;
    w=std::min(w,width()-x);
    h=std::min(h,height()-y);
    if(!canvas)return false;
    for(int yy=y;yy<y+h;yy++)std::fill(canvas+yy*width()+x,canvas+yy*width()+x+w,color);
    return true;
  }
  // Tiny bitmap font, only known display labels/IP. UTF-8 responses stay in Dashboard.
  const uint8_t* glyph(char c){
    static const uint8_t digits[10][5]={
      {
        62,81,73,69,62 
      }
      ,{
        0,66,127,64,0 
      }
      ,{
        66,97,81,73,70 
      }
      ,{
        33,65,69,75,49 
      }
      ,{
        24,20,18,127,16 
      }
      ,{
        39,69,69,69,57 
      }
      ,{
        60,74,73,73,48 
      }
      ,{
        1,113,9,5,3 
      }
      ,{
        54,73,73,73,54 
      }
      ,{
        6,73,73,41,30 
      }
    }
    ;
    static const uint8_t blank[5]={
    }
    ,dot[5]={
      0,96,96,0,0 
    }
    ,colon[5]={
      0,54,54,0,0 
    }
    ,dash[5]={
      8,8,8,8,8 
    }
    ;
    static const uint8_t letters[26][5]={
      {
        126,17,17,17,126 
      }
      ,{
        127,73,73,73,54 
      }
      ,{
        62,65,65,65,34 
      }
      ,{
        127,65,65,34,28 
      }
      ,{
        127,73,73,73,65 
      }
      ,{
        127,9,9,9,1 
      }
      ,{
        62,65,73,73,122 
      }
      ,{
        127,8,8,8,127 
      }
      ,{
        0,65,127,65,0 
      }
      ,{
        32,64,65,63,1 
      }
      ,{
        127,8,20,34,65 
      }
      ,{
        127,64,64,64,64 
      }
      ,{
        127,2,12,2,127 
      }
      ,{
        127,4,8,16,127 
      }
      ,{
        62,65,65,65,62 
      }
      ,{
        127,9,9,9,6 
      }
      ,{
        62,65,81,33,94 
      }
      ,{
        127,9,25,41,70 
      }
      ,{
        70,73,73,73,49 
      }
      ,{
        1,1,127,1,1 
      }
      ,{
        63,64,64,64,63 
      }
      ,{
        31,32,64,32,31 
      }
      ,{
        63,64,56,64,63 
      }
      ,{
        99,20,8,20,99 
      }
      ,{
        7,8,112,8,7 
      }
      ,{
        97,81,73,69,67 
      }
    }
    ;
    if(c>='0'&&c<='9')return digits[c-'0'];
    if(c>='a'&&c<='z')c-=32;
    if(c>='A'&&c<='Z')return letters[c-'A'];
    return c=='.'?dot:c==':'?colon:c=='-'?dash:blank;
  }
  void text(int x,int y,const std::string& s,uint16_t color,int scale=1){
    for(char c:s){
      auto g=glyph(c);
      for(int a=0;a<5;a++)for(int b=0;b<7;b++)if(g[a]&(1<<b))rectangle(x+a*scale,y+b*scale,scale,scale,color);
      x+=6*scale;
      if(x+5*scale>=width())break;
    }
  }
  void draw(){
    std::string face,test;
    int rot;
    {
      Lock l;
      face=expression;
      test=pattern;
      rot=rotation;
      dirty=false;
    }
    uint8_t mad[]={
      0xc8,0xa8,0x08,0x68 
    }
    ;
    static int old_rot=-1,old_x=-1,old_y=-1;
    if(rot!=old_rot||xoff!=old_x||yoff!=old_y){
      force_flush=true;
      old_rot=rot;old_x=xoff;old_y=yoff;cmd(0x36,&mad[rot],1);
    }
    if(test!="face"){
      uint16_t color=test=="red"?0xf800:test=="green"?0x07e0:test=="blue"?0x001f:test=="white"?0xffff:0;
      rectangle(0,0,width(),height(),color);
      // White border + corner markers exposes offset/orientation, on black otherwise.
      uint16_t border=test=="white"?0:0xffff;
      rectangle(0,0,width(),1,border);
      rectangle(0,height()-1,width(),1,border);
      rectangle(0,0,1,height(),border);
      rectangle(width()-1,0,1,height(),border);
      text(3,3,"TL",border);
      text(width()-15,height()-10,"BR",border);
      return;
    }
    rectangle(0,0,width(),height(),0);
    text(5,5,"TEO",0x07ff,2);
    text(48,8,"TEST.6",0xffff);
    auto update=auto_ota_display();
    if(!update.empty()){
      text(5,35,update,0xffe0,2);
      return;
    }
    auto*ai=xiaozhi_test_status();
    auto val=[&](const char*k){auto*v=cJSON_GetObjectItem(ai,k);return std::string(cJSON_IsString(v)?v->valuestring:"");};
    std::string content=val("answer"),question=val("stt"),ai_state=val("state");
    bool ai_busy=cJSON_IsTrue(cJSON_GetObjectItem(ai,"busy"));
    cJSON_Delete(ai);
    if(!content.empty()||!question.empty()||auto_voice||ai_busy){
      std::string body=question.empty()?content:"Bạn: "+question+(content.empty()?"":"\nTèo: "+content);
      if(body.empty())body=ai_busy?"Đang lắng nghe và suy nghĩ...":"Hãy nói với Tèo";
      static std::string last;static int64_t page_start=0;
      if(last!=body){last=body;page_start=esp_timer_get_time();}
      auto lines=vn_wrap(body,(width()-8)/10);
      int per=std::max(1,(height()-56)/15),pages=(lines.size()+per-1)/per;
      int page=((esp_timer_get_time()-page_start)/6000000)%std::max(1,pages);
      bool talking=speaker_active();
      text(4,23,talking?"SPEAKING":ai_busy?"THINKING":auto_voice?"LISTENING":"READY",0x07e0);
      uint16_t emotion=talking?0x07ff:ai_busy?0xffe0:0x07e0;
      rectangle(width()-20,23,4,ai_busy?2:5,emotion);rectangle(width()-10,23,4,5,emotion);
      rectangle(width()-17,31,10,talking?3:1,emotion);
      for(int i=0;i<per&&page*per+i<int(lines.size());i++)unicode_line(4,40+15*i,lines[page*per+i],0xffff);
      text(4,height()-12,std::to_string(page+1)+"/"+std::to_string(pages),0x07ff);
      return;
    }
    int cx=width()/2,cy=height()/2-8;
    uint16_t c=face=="angry"?0xf800:face=="sad"?0x001f:face=="listening"?0x07e0:0x07ff;
    if(face=="sleep"||face=="blink"){
      rectangle(cx-38,cy,23,3,c);
      rectangle(cx+15,cy,23,3,c);
    }
    else {
      rectangle(cx-38,cy-10,20,face=="thinking"?10:22,c);
      rectangle(cx+18,cy-10,20,22,c);
    }
    for(int i=-20;i<=20;i++){
      int yy=(face=="sad"||face=="angry")?cy+37-std::abs(i)/3:cy+28+std::abs(20-std::abs(i))/3;
      rectangle(cx+i,yy,2,face=="speaking"?8:3,c);
    }
    text(5,height()-37,face,c);
    auto* n=cJSON_Parse(network_json().c_str());
    auto* ip=cJSON_GetObjectItem(n,"ip");
    bool wifi=cJSON_IsTrue(cJSON_GetObjectItem(n,"connected"));
    text(5,height()-25,wifi?"WIFI ON":"WIFI OFF",0xffff);
    text(5,height()-15,wifi&&cJSON_IsString(ip)?ip->valuestring:"AP192.168.4.1",0xffff);
    cJSON_Delete(n);
    if(face=="blink"){
      Lock l;
      expression="normal";
      dirty=true;
    }
  }
  void display_task(void*){
    spi_bus_config_t b{
    }
    ;
    b.mosi_io_num=11;
    b.miso_io_num=-1;
    b.sclk_io_num=12;
    b.quadwp_io_num=-1;
    b.quadhd_io_num=-1;
    b.max_transfer_sz=64;
    esp_err_t e=spi_bus_initialize(SPI2_HOST,&b,SPI_DMA_DISABLED);
    if(e==ESP_OK){
      spi_device_interface_config_t d{
      }
      ;
      d.clock_speed_hz=10000000;
      d.mode=0;
      d.spics_io_num=14;
      d.queue_size=1;
      e=spi_bus_add_device(SPI2_HOST,&d,&panel);
    }
    gpio_set_direction(GPIO_NUM_10,GPIO_MODE_OUTPUT);
    gpio_set_direction(GPIO_NUM_9,GPIO_MODE_OUTPUT);
    gpio_set_level(GPIO_NUM_9,0);
    vTaskDelay(pdMS_TO_TICKS(30));
    gpio_set_level(GPIO_NUM_9,1);
    vTaskDelay(pdMS_TO_TICKS(150));
    if(e==ESP_OK){
      bool ok=cmd(0x01);
      vTaskDelay(pdMS_TO_TICKS(150));
      ok=cmd(0x11)&&ok;
      vTaskDelay(pdMS_TO_TICKS(150));
      const uint8_t fmt=5,fr[]={
        1,0x2c,0x2d 
      }
      ,power[]={
        0xa2,2,0x84 
      }
      ,vcom=0x0e;
      ok=cmd(0xb1,fr,3)&&ok;
      ok=cmd(0xb2,fr,3)&&ok;
      ok=cmd(0xc0,power,3)&&ok;
      ok=cmd(0xc5,&vcom,1)&&ok;
      ok=cmd(0x3a,&fmt,1)&&ok;
      ok=cmd(0x13)&&ok;
      ok=cmd(0x29)&&ok;
      vTaskDelay(pdMS_TO_TICKS(100));
      e=ok?ESP_OK:ESP_FAIL;
    }
    {
      Lock l;
      display_error=e;
      panel_ready=e==ESP_OK;
    }
    log_event(e==ESP_OK?"TFT: gửi khởi tạo ST7735 RGB565; cần quan sát panel thực":"TFT: lỗi SPI; các dịch vụ khác tiếp tục");
    canvas=(uint16_t*)heap_caps_calloc(160*160,2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    previous=(uint16_t*)heap_caps_malloc(160*160*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!canvas||!previous){log_event("TFT framebuffer: thiếu PSRAM");vTaskDelete(nullptr);return;}
    std::fill(previous,previous+160*160,0xffff);
    int count=0;
    for(;;){
      bool render;
      {
        Lock l;
        render=panel_ready&&(dirty||++count>=2);
      }
      if(render){
        draw();
        flush();
        count=0;
      }
      vTaskDelay(pdMS_TO_TICKS(200));
    }
  }
  void mic_task(void*){
    i2s_chan_config_t ch=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0,I2S_ROLE_MASTER);
    ch.dma_desc_num=6;
    ch.dma_frame_num=256;
    auto e=i2s_new_channel(&ch,nullptr,&rx);
    if(e==ESP_OK){
      i2s_std_config_t cfg{
      }
      ;
      cfg.clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(16000);
      cfg.slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT,I2S_SLOT_MODE_STEREO);
      cfg.slot_cfg.slot_mask=I2S_STD_SLOT_BOTH;
      cfg.gpio_cfg.mclk=I2S_GPIO_UNUSED;
      cfg.gpio_cfg.bclk=GPIO_NUM_17;
      cfg.gpio_cfg.ws=GPIO_NUM_15;
      cfg.gpio_cfg.dout=I2S_GPIO_UNUSED;
      cfg.gpio_cfg.din=GPIO_NUM_16;
      e=i2s_channel_init_std_mode(rx,&cfg);
      if(e==ESP_OK)e=i2s_channel_enable(rx);
    }
    {
      Lock l;
      mic_error=e;
      mic_ready=e==ESP_OK;
    }
    if(e!=ESP_OK){
      log_event("MIC: lỗi I2S RX; không chờ vô hạn");
      vTaskDelete(nullptr);
      return;
    }
    log_event("MIC: I2S RX 16kHz stereo slots LEFT/RIGHT -> selected PCM16 mono WAV; gain8 default; không phát loa");
    bool rx_running=true;
    int32_t raw[512];
    double dc=0;
    int previous_channel=-1;
    for(;;){
      if(!mic_enabled){
        if(rx_running){i2s_channel_disable(rx);rx_running=false;}
        {Lock l;rms=peak=0;recording=false;}
        vTaskDelay(pdMS_TO_TICKS(100));continue;
      }
      if(!rx_running){e=i2s_channel_enable(rx);rx_running=e==ESP_OK;if(!rx_running){vTaskDelay(pdMS_TO_TICKS(100));continue;}}
      if(!boot_voice_applied&&boot_voice&&network_sta_connected()&&time(nullptr)>=1704067200){
        auto*st=xiaozhi_test_status();bool configured=cJSON_IsTrue(cJSON_GetObjectItem(st,"configured"));cJSON_Delete(st);
        if(configured){auto_voice=true;boot_voice_applied=true;vehicle_stop_all("boot_voice_opt_in");log_event("AI auto voice enabled by saved user permission");}
      }
      size_t n=0;
      e=i2s_channel_read(rx,raw,sizeof(raw),&n,100);
      int16_t pcm[256];
      int cnt=n/8,p=0,left=0,right=0,zeros=0,clips=0;
      double sum=0;
      int channel=mic_channel.load(),gain=mic_gain.load();
      if(channel!=previous_channel){
        dc=0;
        previous_channel=channel;
      }
      if(e!=ESP_OK||!cnt){
        Lock l;
        read_errors++;
        mic_error=e;
        vTaskDelay(pdMS_TO_TICKS(10));
        continue;
      }
      auto stats=pcm_convert(raw,cnt,channel,gain,dc,pcm);
      p=stats.peak;
      left=stats.left;
      right=stats.right;
      zeros=stats.zeros;
      clips=stats.clips;
      sum=stats.sum;
      {
        Lock l;
        samples+=cnt;
        zero_samples+=zeros;
        clipped+=clips;
        raw_peak_left=left;
        raw_peak_right=right;
        blocks++;
        last_audio=esp_timer_get_time()/1000;
        peak=p;
        rms=int(std::sqrt(sum/cnt));
        mic_error=ESP_OK;
        if(p>16)last_signal=last_audio;
        if(!p)zero_blocks++;
        if(recording&&recording_data){
          int copy=std::min(cnt,record_capacity-record_samples);
          memcpy(recording_data+record_samples,pcm,copy*2);
          record_samples+=copy;
          if(record_samples>=record_capacity)recording=false;
        }
      }
      voice_feed(pcm,cnt,int(std::sqrt(sum/cnt)));
    }
  }
  esp_err_t reply(httpd_req_t* r,cJSON* o){
    char* p=cJSON_PrintUnformatted(o);
    httpd_resp_set_type(r,"application/json");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    auto e=httpd_resp_send(r,p?p:"{}",HTTPD_RESP_USE_STRLEN);
    cJSON_free(p);
    cJSON_Delete(o);
    return e;
  }
  cJSON* snapshot(){
    auto*o=cJSON_CreateObject();
    {
      Lock l;
      cJSON_AddBoolToObject(o,"display_initialized",panel_ready);
      cJSON_AddStringToObject(o,"display_error",esp_err_to_name(display_error));
      cJSON_AddStringToObject(o,"display_verification","SPI transmit only; visually verify ST7735 controller/color/offset");
      cJSON_AddStringToObject(o,"expression",expression.c_str());
      cJSON_AddStringToObject(o,"pattern",pattern.c_str());
      cJSON_AddNumberToObject(o,"rotation",rotation.load());
      cJSON_AddNumberToObject(o,"x_offset",xoff.load());
      cJSON_AddNumberToObject(o,"y_offset",yoff.load());
      cJSON_AddBoolToObject(o,"mic_initialized",mic_ready);
      cJSON_AddStringToObject(o,"mic_error",esp_err_to_name(mic_error));
      cJSON_AddNumberToObject(o,"rms",rms);
      cJSON_AddNumberToObject(o,"peak",peak);
      cJSON_AddNumberToObject(o,"blocks",blocks);
      cJSON_AddNumberToObject(o,"zero_blocks",zero_blocks);
      cJSON_AddNumberToObject(o,"read_errors",read_errors);
      auto now=esp_timer_get_time()/1000;
      bool fresh=last_audio>0&&now-last_audio<1000;
      bool signal=fresh&&last_signal>0&&now-last_signal<1500;
      cJSON_AddNumberToObject(o,"samples",samples);
      cJSON_AddNumberToObject(o,"zero_percent",samples?100.0*zero_samples/samples:0);
      cJSON_AddNumberToObject(o,"clipping",clipped);
      cJSON_AddNumberToObject(o,"raw_peak_left",raw_peak_left);
      cJSON_AddNumberToObject(o,"raw_peak_right",raw_peak_right);
      cJSON_AddNumberToObject(o,"mic_channel",mic_channel.load());
      cJSON_AddNumberToObject(o,"mic_gain",mic_gain.load());
      cJSON_AddBoolToObject(o,"data_fresh",fresh);
      cJSON_AddBoolToObject(o,"signal_detected",signal);
      cJSON_AddStringToObject(o,"mic_status",!mic_enabled?"MIC đã tắt theo lựa chọn người dùng":!mic_ready?"I2S lỗi":!fresh?"Không nhận dữ liệu I2S":signal?"Có tín hiệu; nghe WAV để xác nhận":"Không có tín hiệu hoặc đang im lặng; kiểm tra dây/kênh trái");
      cJSON_AddBoolToObject(o,"recording",recording);
      cJSON_AddNumberToObject(o,"record_samples",record_samples);
      cJSON_AddNumberToObject(o,"sample_rate",16000);
      cJSON_AddItemToObject(o,"speaker",speaker_status());
      cJSON_AddBoolToObject(o,"auto_voice",auto_voice.load());
      cJSON_AddBoolToObject(o,"mic_enabled",mic_enabled.load());
      cJSON_AddBoolToObject(o,"boot_voice",boot_voice.load());
      cJSON_AddItemToObject(o,"ai",xiaozhi_test_status());
    }
    cJSON_AddItemToObject(o,"ota",auto_ota_status());
    return o;
  }
  esp_err_t status(httpd_req_t*r){
    if(!authorize(r))return ESP_OK;
    return reply(r,snapshot());
  }
  bool number(cJSON*o,const char*k,int lo,int hi,int&v){
    auto*n=cJSON_GetObjectItem(o,k);
    if(!cJSON_IsNumber(n)||n->valuedouble!=n->valueint||n->valueint<lo||n->valueint>hi)return false;
    v=n->valueint;
    return true;
  }
  esp_err_t control(httpd_req_t*r){
    if(!authorize(r))return ESP_OK;
    if(r->content_len<2||r->content_len>2048)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid body");
    std::string s(r->content_len,'\0');
    int got=0;
    while(got<r->content_len){
      int n=httpd_req_recv(r,s.data()+got,r->content_len-got);
      if(n<=0)return ESP_FAIL;
      got+=n;
    }
    auto*o=cJSON_ParseWithLength(s.data(),s.size());
    auto*a=cJSON_GetObjectItem(o,"action");
    std::string action=cJSON_IsString(a)?a->valuestring:"";
    bool ok=false;
    std::string message="Thông số không hợp lệ";
    {
      Lock l;
      if(action=="voice_preferences"){
        auto*m=cJSON_GetObjectItem(o,"mic_enabled"),*b=cJSON_GetObjectItem(o,"boot_voice");
        if(cJSON_IsBool(m)&&cJSON_IsBool(b)){
          Settings prefs("teo_voice",true);mic_enabled=cJSON_IsTrue(m);boot_voice=cJSON_IsTrue(b);
          prefs.SetBool("mic",mic_enabled);prefs.SetBool("boot",boot_voice);
          boot_voice_applied=true;
          if(!mic_enabled){auto_voice=false;xiaozhi_cancel();recording=false;}
          ok=true;message="Đã lưu quyền MIC và tự hội thoại sau khởi động; không tự mở khóa motor";
        }
      }
      else if(action=="clock_sync"){
        auto*v=cJSON_GetObjectItem(o,"unix_time");
        if(cJSON_IsNumber(v)&&v->valuedouble>=1767225600&&v->valuedouble<=4102444800){
          timeval tv{time_t(v->valuedouble),0};ok=settimeofday(&tv,nullptr)==0;message="Giờ do người dùng/trình duyệt cung cấp; TLS vẫn kiểm chứng CA/hostname/date";
        }
      }
      else if(action=="speaker") {ok=speaker_control(o);message=ok?"Đã gửi cấu hình/test I2S; nghe loa để xác nhận":"I2S TX lỗi hoặc cấu hình sai";}
      else if(action=="auto_voice"){
        auto*v=cJSON_GetObjectItem(o,"enabled");
        auto*status=xiaozhi_test_status();bool configured=cJSON_IsTrue(cJSON_GetObjectItem(status,"configured"));cJSON_Delete(status);
        if(cJSON_IsBool(v)&&(!cJSON_IsTrue(v)||(configured&&mic_enabled&&mic_ready&&voice_pcm&&network_sta_connected()))){
          auto_voice=cJSON_IsTrue(v);vehicle_stop_all("voice_mode_locked");
          if(!auto_voice)xiaozhi_cancel();
          ok=true;message=auto_voice?"Nghe tự động theo VAD; không có wake word; motor khóa":"Đã dừng hội thoại tự động";
        }else message="Cần MIC sẵn sàng, Wi-Fi STA và cấu hình WSS trước khi bật nghe";
      }
      else if(action.rfind("ota_",0)==0){
        auto_voice=false;xiaozhi_cancel();
        ok=auto_ota_control(o,message);
      }
      else if(action=="ai_discover"){
        ok=xiaozhi_discover(o,message);
      }
      else if(action=="ai_config"){
        ok=xiaozhi_test_config(o,message);
      }
      else if(action=="ai_test"){
        if(mic_enabled&&!recording&&recording_data&&record_samples>=16000){
          vehicle_stop_all("ai_asr_test_locked");
          ok=xiaozhi_test_run(recording_data,record_samples,message);
        }
        else message="Ghi âm 5 giây trước khi thử ASR";
      }
      else if(action=="mic_config"){
        int ch,g;
        if(!recording&&number(o,"channel",0,1,ch)&&number(o,"gain",1,32,g)){
          mic_channel=ch;
          mic_gain=g;
          samples=zero_samples=clipped=0;
          ok=true;
          message="Đã chọn kênh/gain; cần ghi và nghe WAV thực";
        }
      }
      else if(action=="record"){
        if(mic_enabled&&mic_ready&&recording_data&&!recording){
          record_samples=0;
          recording=true;
          ok=true;
          message="Đang ghi 5 giây dữ liệu I2S thực";
        }
        else message="I2S/bộ nhớ chưa sẵn sàng hoặc đang ghi";
      }
      else if(action=="display"){
        auto*f=cJSON_GetObjectItem(o,"expression"),*p=cJSON_GetObjectItem(o,"pattern");
        int rot=0,x=0,y=0;
        std::string face=cJSON_IsString(f)?f->valuestring:"happy",test=cJSON_IsString(p)?p->valuestring:"face";
        bool validface=face=="normal"||face=="angry"||face=="speaking"||face=="blink"||face=="happy"||face=="sad"||face=="sleep"||face=="listening"||face=="thinking";
        bool validtest=test=="face"||test=="red"||test=="green"||test=="blue"||test=="white"||test=="black";
        if(validface&&validtest&&number(o,"rotation",0,3,rot)&&number(o,"x_offset",0,32,x)&&number(o,"y_offset",0,32,y)){
          expression=face;
          pattern=test;
          rotation=rot;
          xoff=x;
          yoff=y;
          dirty=true;
          ok=panel_ready;
          message=ok?"Đã xếp lệnh vẽ; cần quan sát màu/chiều trên TFT":"TFT lỗi SPI; lệnh chưa thực hiện";
        }
      }
    }
    cJSON_Delete(o);
    auto*out=cJSON_CreateObject();
    cJSON_AddBoolToObject(out,"ok",ok);
    cJSON_AddStringToObject(out,"message",message.c_str());
    return reply(r,out);
  }
  void u16(uint8_t*p,uint16_t n){
    p[0]=n;
    p[1]=n>>8;
  }
  void u32(uint8_t*p,uint32_t n){
    for(int i=0;i<4;i++)p[i]=n>>(i*8);
  }
  esp_err_t wav(httpd_req_t*r){
    if(!authorize(r))return ESP_OK;
    int count;
    {
      Lock l;
      if(recording||!recording_data||record_samples==0)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Chưa có WAV hoàn chỉnh");
      count=record_samples;
    }
    uint8_t h[44]={
    }
    ;
    memcpy(h,"RIFF",4);
    u32(h+4,36+count*2);
    memcpy(h+8,"WAVEfmt ",8);
    u32(h+16,16);
    u16(h+20,1);
    u16(h+22,1);
    u32(h+24,16000);
    u32(h+28,32000);
    u16(h+32,2);
    u16(h+34,16);
    memcpy(h+36,"data",4);
    u32(h+40,count*2);
    httpd_resp_set_type(r,"audio/wav");
    httpd_resp_set_hdr(r,"Content-Disposition","attachment; filename=teo-inmp441-16k.wav");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    if(httpd_resp_send_chunk(r,(char*)h,44)!=ESP_OK)return ESP_FAIL;
    // Single HTTP server task serializes record requests and this download.
    for(int pos=0;pos<count;pos+=1024)if(httpd_resp_send_chunk(r,(char*)(recording_data+pos),std::min(1024,count-pos)*2)!=ESP_OK)return ESP_FAIL;
    return httpd_resp_send_chunk(r,nullptr,0);
  }
  esp_err_t diagnostic(httpd_req_t*r){
    if(!authorize(r))return ESP_OK;
    auto*o=cJSON_CreateObject();
    cJSON_AddStringToObject(o,"release",teo_ota::release);
    cJSON_AddStringToObject(o,"hardware_verification","Not a physical test; no motor movement performed");
    uint32_t flash=0;
    esp_flash_get_size(nullptr,&flash);
    cJSON_AddNumberToObject(o,"flash",flash);
    cJSON_AddNumberToObject(o,"psram",esp_psram_is_initialized()?esp_psram_get_size():0);
    cJSON_AddNumberToObject(o,"free_internal",heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    cJSON_AddBoolToObject(o,"storage_ok",storage_ok);
    cJSON_AddItemToObject(o,"wifi",cJSON_Parse(network_json().c_str()));
    cJSON_AddItemToObject(o,"motor",vehicle_status());
    auto*h=snapshot();
    auto*ai=cJSON_GetObjectItem(h,"ai");
    for(auto k:{
      "stt","answer","activation" 
    }
    )cJSON_DeleteItemFromObject(ai,k);
    cJSON_AddItemToObject(o,"hardware",h);
    auto*d=cJSON_AddObjectToObject(o,"not_installed");
    for(auto k:{
      "servo_gpio40","hcsr04_gpio38_39","funduino_gpio1_2_41" 
    }
    )cJSON_AddStringToObject(d,k,"disabled");
    cJSON_AddStringToObject(o,"motor_power","not_measured; test supply voltage and L298N voltage drop physically");
    return reply(r,o);
  }
  extern const char html[] asm("_binary_hardware_html_start");
  esp_err_t page(httpd_req_t*r){
    httpd_resp_set_type(r,"text/html; charset=utf-8");
    httpd_resp_set_hdr(r,"Content-Security-Policy","default-src 'self'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; media-src 'self' blob:; frame-ancestors 'none'");
    return httpd_resp_send(r,html,HTTPD_RESP_USE_STRLEN);
  }
}
void hardware_start(){
  guard=xSemaphoreCreateMutex();
  {Settings prefs("teo_voice");mic_enabled=prefs.GetBool("mic",true);boot_voice=prefs.GetBool("boot",false);}
  xiaozhi_test_init();
  speaker_init();
  voice_pcm=(int16_t*)heap_caps_malloc(record_capacity*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  recording_data=(int16_t*)heap_caps_malloc(record_capacity*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  if(!recording_data)log_event("MIC: thiếu PSRAM cho WAV; vẫn thử mức âm");
  if(xTaskCreate(display_task,"tft_test",8192,nullptr,2,nullptr)!=pdPASS)log_event("TFT task không tạo được");
  if(xTaskCreate(mic_task,"i2s_rx_test",6144,nullptr,4,nullptr)!=pdPASS)log_event("MIC task không tạo được");
}
void hardware_register(httpd_handle_t s){
  struct Route{
    const char*path;
    httpd_method_t method;
    esp_err_t(*handler)(httpd_req_t*);
  }
  ;
  for(auto r:{
    Route{
      "/",HTTP_GET,page 
    }
    ,Route{
      "/hardware",HTTP_GET,page 
    }
    ,Route{
      "/api/hardware",HTTP_GET,status 
    }
    ,Route{
      "/api/hardware",HTTP_POST,control 
    }
    ,Route{
      "/api/mic.wav",HTTP_GET,wav 
    }
    ,Route{
      "/api/diagnostics",HTTP_GET,diagnostic 
    }
  }
  ){
    httpd_uri_t u{
    }
    ;
    u.uri=r.path;
    u.method=r.method;
    u.handler=r.handler;
    ESP_ERROR_CHECK(httpd_register_uri_handler(s,&u));
  }
}
