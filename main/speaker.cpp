#include "speaker.hpp"
#include "teo.hpp"
#include "driver/i2s_std.h"
#include "opus.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstring>
namespace {
struct Packet { int n; unsigned char data[1500]; };
QueueHandle_t queue;
i2s_chan_handle_t tx=nullptr;
std::atomic<bool> ready{false},tts{false},tone{false},enabled{true};
std::atomic<int> volume{35},rate{24000},errors{0},frames{0};
std::atomic<int64_t> last_play{0};
void play(const int16_t* pcm,int count,int hz){
 if(!ready||!enabled)return;
 static int current=0;
 if(current!=hz){
  i2s_channel_disable(tx); i2s_std_clk_config_t clk=I2S_STD_CLK_DEFAULT_CONFIG(uint32_t(hz));
  auto e=i2s_channel_reconfig_std_clock(tx,&clk); if(e==ESP_OK)e=i2s_channel_enable(tx);
  if(e!=ESP_OK){errors++;return;}current=hz;
 }
 int16_t stereo[512];
 for(int p=0;p<count;p+=256){
  int n=std::min(256,count-p),v=volume.load();
  for(int i=0;i<n;i++)stereo[2*i]=stereo[2*i+1]=int(pcm[p+i])*v/100;
  size_t written=0;
  if(i2s_channel_write(tx,stereo,n*4,&written,200)!=ESP_OK||written!=size_t(n*4)){errors++;return;}
  last_play=esp_timer_get_time();
 }
}
void worker(void*){
 i2s_chan_config_t ch=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1,I2S_ROLE_MASTER);
 auto e=i2s_new_channel(&ch,&tx,nullptr);
 if(e==ESP_OK){
  i2s_std_config_t c{};c.clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(24000);
  c.slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO);
  c.gpio_cfg.mclk=I2S_GPIO_UNUSED;c.gpio_cfg.bclk=GPIO_NUM_13;c.gpio_cfg.ws=GPIO_NUM_18;c.gpio_cfg.dout=GPIO_NUM_8;c.gpio_cfg.din=I2S_GPIO_UNUSED;
  e=i2s_channel_init_std_mode(tx,&c);if(e==ESP_OK)e=i2s_channel_enable(tx);
 }
 ready=e==ESP_OK;log_event("PCM5102A I2S1 TX: "+std::string(esp_err_to_name(e))+"; cần amp/loa để xác nhận âm thanh");
 OpusDecoder* decoder=nullptr;int decoder_rate=0;
 Packet packet;int16_t pcm[5760];
 for(;;){
  if(tone.exchange(false)&&ready){
   int16_t wave[240];for(int b=0;b<50;b++){for(int i=0;i<240;i++)wave[i]=int16_t(6000*sin(2*3.141592653589793*440*(b*240+i)/24000));play(wave,240,24000);}
  }
  if(xQueueReceive(queue,&packet,pdMS_TO_TICKS(30))!=pdTRUE)continue;
  int hz=rate.load();
  if(decoder_rate!=hz||!decoder){if(decoder)opus_decoder_destroy(decoder);int err;decoder=opus_decoder_create(hz,1,&err);decoder_rate=hz;if(err!=OPUS_OK){errors++;decoder=nullptr;}}
  if(!decoder)continue;
  int n=opus_decode(decoder,packet.data,packet.n,pcm,5760,0);
  if(n<0){errors++;continue;}frames++;play(pcm,n,hz);
 }
}
}
void speaker_init(){
 // Queue payload is copied by CPU, not DMA. Keep its 48KB in PSRAM; queue control/stacks stay internal.
 auto*storage=(uint8_t*)heap_caps_malloc(32*sizeof(Packet),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 auto*control=(StaticQueue_t*)heap_caps_malloc(sizeof(StaticQueue_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
 if(storage&&control)queue=xQueueCreateStatic(32,sizeof(Packet),storage,control);
 if(!queue){heap_caps_free(storage);heap_caps_free(control);log_event("PCM5102A: thiếu PSRAM/control queue; loa vô hiệu hóa");return;}
 if(xTaskCreate(worker,"speaker_tx",24576,nullptr,3,nullptr)!=pdPASS){vQueueDelete(queue);queue=nullptr;heap_caps_free(storage);heap_caps_free(control);log_event("PCM5102A: không tạo được task loa; các dịch vụ khác tiếp tục");}
}
bool speaker_packet(const char*p,size_t n){if(!queue||n==0||n>1500)return false;Packet b{};b.n=n;memcpy(b.data,p,n);if(xQueueSend(queue,&b,0)!=pdTRUE){errors++;return false;}return true;}
bool speaker_rate(int hz){if(hz!=8000&&hz!=12000&&hz!=16000&&hz!=24000&&hz!=48000)return false;rate=hz;return true;}
bool speaker_active(){return tts||tone||(queue&&uxQueueMessagesWaiting(queue)>0)||esp_timer_get_time()-last_play.load()<700000;}
void speaker_tts(bool v){tts=v;}
cJSON*speaker_status(){auto*o=cJSON_CreateObject();cJSON_AddBoolToObject(o,"initialized",ready);cJSON_AddBoolToObject(o,"enabled",enabled);cJSON_AddBoolToObject(o,"active",speaker_active());cJSON_AddNumberToObject(o,"volume",volume);cJSON_AddNumberToObject(o,"decoded_frames",frames);cJSON_AddNumberToObject(o,"errors",errors);cJSON_AddStringToObject(o,"verification","I2S writes/decode only; listening on physical amplifier/speaker still required");return o;}
bool speaker_control(cJSON*o){auto*v=cJSON_GetObjectItem(o,"volume"),*en=cJSON_GetObjectItem(o,"enabled");if(cJSON_IsNumber(v)){if(v->valueint<0||v->valueint>100)return false;volume=v->valueint;}if(cJSON_IsBool(en))enabled=cJSON_IsTrue(en);if(cJSON_IsTrue(cJSON_GetObjectItem(o,"test")))tone=true;return ready;}
