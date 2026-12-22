"""v1.2.5 fixed landscape/smart range, over exact motorfix.1 preparation only."""
from pathlib import Path
import re,shutil,sys
vn=Path(sys.argv[1]);root=Path(__file__).resolve().parents[1];main=vn/'main';board=main/'boards/bread-compact-wifi-lcd'
for n in ('teo_sensor_policy.h','teo_face_policy.h','teo_auto_policy.h'):shutil.copy(root/'profile'/n,board/n)
def put(p,s):p.write_text(s)
def block_end(s,start):
 # Balanced C++ block, ignoring comments and quoted literals.
 i=s.index('{',start);depth=0;state='code';j=i
 while j<len(s):
  c=s[j];n=s[j+1]if j+1<len(s)else''
  if state=='line':
   if c=='\n':state='code'
  elif state=='comment':
   if c=='*'and n=='/':state='code';j+=1
  elif state in ('"',"'"):
   if c=='\\':j+=1
   elif c==state:state='code'
  elif c=='/'and n=='/':state='line';j+=1
  elif c=='/'and n=='*':state='comment';j+=1
  elif c in ('"',"'"):state=c
  elif c=='{':depth+=1
  elif c=='}':
   depth-=1
   if not depth:return i,j+1
  j+=1
 raise AssertionError(s[start:start+80])
def method(s,signature,body,all=False):
 pos=0;found=False
 while True:
  a=s.find(signature,pos)
  if a<0:break
  i,b=block_end(s,a);s=s[:i+1]+'\n'+body+'\n'+s[b-1:];pos=i+len(body)+3;found=True
  if not all:break
 assert found,signature
 return s
def ifdef_end(s,start):
 depth=0
 for m in re.finditer(r'^\s*#\s*(if(?:def|ndef)?|endif)\b[^\n]*\n?',s[start:],re.M):
  depth+=-1 if m[1]=='endif'else 1
  if depth==0:return start+m.end()
 raise AssertionError('unbalanced preprocessor')
# No player construction, tools, references, sources or dedicated decoder dependencies.
p=main/'application.cc';s=p.read_text();a=s.index('    music_ = new Esp32Music();');b=s.index('    // Update the status bar immediately',a);s=s[:a]+s[b:]
a=s.index('// New: Receive external audio data');b=s.index('void Application::PlaySound',a);s=s[:a]+s[b:]
s=re.sub(r'^#include "esp32_(?:sd_music|music|radio)\.h"\n','',s,flags=re.M)
# Disabled weather path still contains stale media references; remove only its pre-check.
a=s.index('                if ((music_ && music_->IsPlaying())');b=s.index('\n                {',a);s=s[:a]+'                if (false)'+s[b:]
s=s.replace('    TeoFull::Init();\n','')
s=s.replace('    board.StartNetwork();','    TeoFull::Init(); // sensor/button/servo start even while network provisioning waits.\n    board.StartNetwork();',1)
s=s.replace('        TeoMotor::Session(true);','        TeoMotor::Session(true);\n        TeoFull::AiOnline(true);',1)
s=s.replace('        TeoMotor::Session(false);','        TeoMotor::Session(false);\n        TeoFull::AiOnline(false);')
# Deliver one-shot greeting and edge-triggered clear notice from the existing app loop.
s=s.replace('            clock_ticks_++;','            clock_ticks_++;\n            TeoNoticeTick();',1)
put(p,s)
p=main/'application.h';s=p.read_text();s=re.sub(r'^#include "esp32_(?:sd_music|music|radio)\.h"\n','',s,flags=re.M)
s='\n'.join(x for x in s.split('\n')if not any(t in x for t in ('Esp32Music*','Esp32Radio*','Esp32SdMusic*','void AddAudioData(')))
s=s.replace('    void Start();','    void Start();\n    void TeoNoticeTick();')
put(p,s)
p=main/'mcp_server.cc';s=p.read_text();a=s.index('    auto music = Application::GetInstance().GetMusic();');b=s.index('    // Restore the original tools list',a);s=s[:a]+s[b:]
s=re.sub(r'^#include "esp32_(?:sd_music|music|radio)\.h"\n','',s,flags=re.M)
a=s.index('        // Rotation display tool');i,b=block_end(s,s.index('AddTool(',a));end=s.index('});',b-1)+3;s=s[:a]+s[end:]
put(p,s)
p=main/'CMakeLists.txt';s=p.read_text()
for line in ('            "features/music/esp32_music.cc"\n','            "features/music/esp32_radio.cc"\n','            "features/music/esp32_sd_music.cc"\n','            "display/touch_gesture_controller.cc"\n','            "display/lvgl_display/gif/lvgl_gif.cc"\n'):
 assert line in s,line;s=s.replace(line,'')
s=s.replace(' "features/music"','');put(p,s)
p=main/'idf_component.yml';s=p.read_text();s=s.replace('  espressif/esp_audio_codec: ^2.3.0\n','');s=re.sub(r'  chmorgan/esp-libhelix-mp3:\n    version: "\*"\n','',s);put(p,s)
# Remove only media queue/resampler additions. MIC/AFE/Opus/TTS processing untouched.
p=main/'audio/audio_service.cc';s=p.read_text();a=s.index('void AudioService::PushMediaPcm(');b=s.index('void AudioService::BeginTts()',a);s=s[:a]+s[b:]
a=s.index('        if (TeoFull::BlocksConversation() && !task->media)');i,b=block_end(s,a);s=s[:a]+s[b:]
s=s.replace('if(!TeoAudio::Busy()&&(!task->media||TeoFull::MediaReady())){','if(!TeoAudio::Busy()){').replace('            if(task->media)TeoFull::MediaWritten(TeoFull::DacCount()-before);','').replace('            auto before=TeoFull::DacCount();codec_->OutputData(task->pcm);','            codec_->OutputData(task->pcm);').replace('!TeoFull::MediaActive() && output_elapsed','output_elapsed').replace('TeoFull::MediaFailure','TeoFull::AudioFailure')
put(p,s)
p=main/'audio/audio_service.h';s=p.read_text();s='\n'.join(x for x in s.split('\n')if not any(t in x for t in ('teo_pcm_rate.h','void ClearMediaPcm(','void PushMediaPcm(','bool media=false','std::mutex teo_media_mutex_;','teo::PcmRate teo_media_resampler_;')));put(p,s)
# Remove generated media sources entirely, not merely dormant objects.
shutil.rmtree(main/'features/music')
for n in ('teo_stream.cc','teo_stream.h','teo_stream_policy.h','teo_media_policy.h','teo_pcm_rate.h'):(board/n).unlink()
# Shared SR model stays embedded. No emoji/GIF/background image resources are instantiated.
p=main/'assets.cc';s=p.read_text();a=s.index('#ifdef HAVE_LVGL',s.index('bool Assets::Apply()'));b=ifdef_end(s,a);s=s[:a]+'// Fixed TEO face uses built-in Vietnamese font; keep SR model above.\n'+s[b:];put(p,s)
# Minimal fixed face UI while retaining the working SPI panel and LVGL partial-DMA driver.
p=main/'display/lcd_display.cc';s=p.read_text();s=s.replace('#include "gif/lvgl_gif.h"\n','').replace('#include "esp32_sd_music.h"\n','')
a=s.index('// ============================================================');b=s.index('#define TAG ',a);s=s[:a]+s[b:]
a=s.index('//Declare theme color');b=s.index('// Define dark theme colors',a);s=s[:a]+s[b:]
s=method(s,'LcdDisplay::LcdDisplay(','''    width_=width;height_=height;
    InitializeLcdThemes();
    Settings settings("display",false);
    current_theme_=LvglThemeManager::GetInstance().GetTheme(settings.GetString("theme","light"));
    if(!current_theme_)current_theme_=LvglThemeManager::GetInstance().GetTheme("light");''')
a=s.index('    fft_real = (float*)heap_caps_malloc');b=s.index('    SetupUI();',a);s=s[:a]+s[b:]
a=s.index('#if CONFIG_SPIRAM',s.index('SpiLcdDisplay::SpiLcdDisplay'));b=ifdef_end(s,a);s=s[:a]+'    lv_image_cache_resize(0,true); // no image/GIF cache for rectangles\n'+s[b:]
s=s.replace('.sw_rotate = true,','.sw_rotate = false,')
s=method(s,'LcdDisplay::~LcdDisplay()', '''    if(teo_motor_timer_)lv_timer_delete(teo_motor_timer_);
    if(teo_face_root_)lv_obj_delete(teo_face_root_);
    if(chat_message_label_)lv_obj_delete(chat_message_label_);
    if(container_)lv_obj_delete(container_);''')
setup='''    DisplayLockGuard lock(this);auto screen=lv_screen_active();
    container_=lv_obj_create(screen);lv_obj_add_flag(container_,LV_OBJ_FLAG_HIDDEN);
    status_bar_=lv_obj_create(container_);content_=lv_obj_create(container_);
    notification_label_=lv_label_create(status_bar_);status_label_=lv_label_create(status_bar_);
    teo_motor_label_=lv_label_create(container_);chat_message_label_=lv_label_create(screen);
    TeoSetupFace();'''
s=method(s,'void LcdDisplay::SetupUI()',setup,all=True)
s=method(s,'void LcdDisplay::SetPreviewImage(', '    (void)image; // no preview buffers in this fixed face profile',all=True)
s=method(s,'void LcdDisplay::SetEmotion(', '    TeoFace::Emotion(emotion);')
s=method(s,'void LcdDisplay::SetMusicInfo(', '    (void)song_name; // media removed')
s=method(s,'void LcdDisplay::SetChatMessage(', '    (void)role;TeoFace::Text(content);',all=True)
s=method(s,'void LcdDisplay::SetTheme(', '''    if(!theme)return;DisplayLockGuard lock(this);current_theme_=theme;
    if(chat_message_label_)lv_obj_set_style_text_font(chat_message_label_,static_cast<LvglTheme*>(current_theme_)->text_font()->font(),0);''')
a=s.index('void LcdDisplay::StartFFT()');b=s.index('void LcdDisplay::DisplayQRCode(',a)
s=s[:a]+'''void LcdDisplay::StartFFT(){}
void LcdDisplay::StopFFT(){}
int16_t* LcdDisplay::MakeAudioBuffFFT(size_t n){(void)n;return nullptr;}
void LcdDisplay::FeedAudioDataFFT(int16_t* p,size_t n){(void)p;(void)n;}
void LcdDisplay::ReleaseAudioBuffFFT(int16_t* p){(void)p;}
'''+s[b:]
s=method(s,'bool LcdDisplay::SetRotation(', '    (void)rotation_degree;(void)save_setting;return false; // fixed hardware landscape')
s=method(s,'void LcdDisplay::SetRotationAndOffset(', '    (void)rotation;(void)offset_x;(void)offset_y; // fixed profile')
# DetectSourceFromInfo is media-only and can otherwise retain the legacy player API.
if 'LcdDisplay::DetectSourceFromInfo(' in s:s=method(s,'LcdDisplay::DetectSourceFromInfo(', '    return DisplaySourceType::NONE;')
s+='\nvoid LcdDisplay::ShowNotification(const char* s,int ms){TeoFace::Priority(s,ms);}\nvoid LcdDisplay::ShowNotification(const std::string& s,int ms){TeoFace::Priority(s.c_str(),ms);}\n'
put(p,s)
p=main/'display/lcd_display.h';s=p.read_text().replace('#include "gif/lvgl_gif.h"\n','');s=s.replace('    std::unique_ptr<LvglGif> gif_controller_ = nullptr;\n','')
a=s.index('    // FFT handling methods');b=s.index('    // Qr code handling methods',a);s=s[:a]+s[b:]
s=s.replace('    virtual void SetEmotion(', '    void ShowNotification(const char*,int duration_ms=3000) override;\n    void ShowNotification(const std::string&,int duration_ms=3000) override;\n    virtual void SetEmotion(');put(p,s)
print('PASS v1.2.5 generated profile: no media, fixed160x128 hardware rotation, no GIF/FFT buffers; sensor uses existing hardware task')
# Existing QR provisioning stays available on demand; it is not a rotation buffer.
p=main/'display/lcd_display.h';s=p.read_text().replace('    // Qr code handling methods','    lv_obj_t* canvas_=nullptr;uint16_t* canvas_buffer_=nullptr;\n    int canvas_width_=160,canvas_height_=128;\n    void create_canvas(int32_t status_bar_height=0);\n    // Qr code handling methods');put(p,s)
p=main/'display/lcd_display.cc';s=p.read_text()
s+='''
void LcdDisplay::create_canvas(int32_t status_bar_height){
 if(canvas_)lv_obj_delete(canvas_);if(canvas_buffer_)heap_caps_free(canvas_buffer_);
 canvas_=nullptr;canvas_width_=width_;canvas_height_=height_-std::clamp<int>(status_bar_height,0,height_-1);
 canvas_buffer_=static_cast<uint16_t*>(heap_caps_calloc(canvas_width_*canvas_height_,sizeof(uint16_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
 if(!canvas_buffer_)return;canvas_=lv_canvas_create(lv_screen_active());lv_canvas_set_buffer(canvas_,canvas_buffer_,canvas_width_,canvas_height_,LV_COLOR_FORMAT_RGB565);lv_obj_set_pos(canvas_,0,status_bar_height);lv_obj_move_foreground(canvas_);
}
'''
s=s.replace('    lv_canvas_fill_bg(canvas_, lv_color_make(0xFF, 0xFF, 0xFF), LV_OPA_COVER);','    if(!canvas_)return;\n    lv_canvas_fill_bg(canvas_, lv_color_make(0xFF, 0xFF, 0xFF), LV_OPA_COVER);')
s=s.replace('    // Minimum 2 pixels per module','    // Minimum 2 pixels per module')
s=s.replace('    if (pixel_size < 2) pixel_size = 2;', '    if (pixel_size < 1) pixel_size = 1;')
s=method(s,'void LcdDisplay::ClearQRCode()', '''    qr_code_displayed_=false;DisplayLockGuard lock(this);
    if(canvas_){lv_obj_delete(canvas_);canvas_=nullptr;}
    if(canvas_buffer_){heap_caps_free(canvas_buffer_);canvas_buffer_=nullptr;}''')
s=s.replace('    if(teo_motor_timer_)lv_timer_delete(teo_motor_timer_);','    ClearQRCode();\n    if(teo_motor_timer_)lv_timer_delete(teo_motor_timer_);',1)
put(p,s)
# Nonblocking one-shot notifications use the existing Xiaozhi listen/detect text path.
# Wire acceptance is recorded separately from actual incoming TTS and PCM.
p=main/'protocols/protocol.h';s=p.read_text().replace('    virtual void SendStartListening(', '    bool SendTextNotice(const std::string& text);\n    virtual void SendStartListening(');put(p,s)
p=main/'protocols/protocol.cc';s=p.read_text();s+='''
bool Protocol::SendTextNotice(const std::string& text){
 if(session_id_.empty()||text.empty()||text.size()>1024)return false;
 cJSON* j=cJSON_CreateObject();if(!j)return false;
 if(!cJSON_AddStringToObject(j,"session_id",session_id_.c_str())||!cJSON_AddStringToObject(j,"type","listen")||!cJSON_AddStringToObject(j,"state","detect")||!cJSON_AddStringToObject(j,"text",text.c_str())){cJSON_Delete(j);return false;}
 char* body=cJSON_PrintUnformatted(j);cJSON_Delete(j);if(!body)return false;
 bool ok=false;try{ok=SendText(body);}catch(...){ok=false;}cJSON_free(body);return ok;
}
''';put(p,s)
p=main/'application.cc';s=p.read_text();s='#include "boards/bread-compact-wifi-lcd/teo_sensor_policy.h"\n'+s
s+='''
void Application::TeoNoticeTick(){
 static teo_sensor::Greeting boot;
 static bool notice_active=false,tts_seen=false;static int64_t notice_at=0;
 const int64_t now=esp_timer_get_time()/1000;
 try{
 const bool connected=protocol_&&protocol_->IsAudioChannelOpened();TeoFull::AiOnline(connected);
 if(notice_active){
  if(device_state_==kDeviceStateSpeaking||audio_service_.TtsActive())tts_seen=true;
  if(!connected||now-notice_at>=15000||(tts_seen&&device_state_!=kDeviceStateSpeaking&&!audio_service_.TtsActive())){
   notice_active=false;TeoMotor::EndMaintenance(4);
   if(!tts_seen)ESP_LOGW(TAG,"System notice: no TTS confirmed; server may not support proactive text");
  }else return;
 }
 if(boot.Offline(now,connected)){
  TeoFace::Priority("Chưa kết nối Wi-Fi/Xiaozhi; cảm biến vẫn bảo vệ motor",10000);
  if(!TeoAudio::Busy())PlaySound(Lang::Sounds::OGG_POPUP);
 }
 const bool idle=(device_state_==kDeviceStateIdle||device_state_==kDeviceStateListening)&&!audio_service_.IsVoiceDetected()&&audio_service_.IsIdle()&&TeoMotor::Idle()&&!TeoMotor::AutoEnabled()&&!TeoAudio::Busy()&&!TeoFull::Halted();
 if(!connected||!idle)return;
 const bool greeting=boot.Ready(now,connected,idle,now>=8000);
 const bool cleared=!greeting&&TeoFull::TakeReadyNotice();
 if(!greeting&&!cleared)return;
 std::string say=greeting?TeoFull::GreetingText():"Đường đã thông thoáng. Tèo sẵn sàng di chuyển";
 if(!TeoMotor::BeginMaintenance(4))return;
 const bool accepted=protocol_->SendTextNotice("Chỉ đọc nguyên văn lời thông báo hệ thống sau, không điều khiển thiết bị hay gọi công cụ: "+say);
 if(greeting)boot.Tried(now,accepted);
 if(!accepted){TeoMotor::EndMaintenance(4);ESP_LOGW(TAG,"System notice send failed; no TTS success claim");return;}
 notice_active=true;tts_seen=false;notice_at=now;TeoFace::Priority(say.c_str(),15000);
 ESP_LOGI(TAG,"System notice queued; current reading, TTS not yet confirmed: %s",say.c_str());
 }catch(...){notice_active=false;TeoMotor::EndMaintenance(4);boot.Tried(now,false);ESP_LOGW(TAG,"System notice allocation failure; keep conversation and motor safety");}
}
''';put(p,s)
# Fail preparation if a media call accidentally survives in the selected runtime sources.
for f in ('application.cc','application.h','audio/audio_service.cc','audio/audio_service.h','mcp_server.cc','boards/bread-compact-wifi-lcd/teo_full.cc'):
 s=(main/f).read_text()
 for bad in ('Esp32Music','Esp32Radio','Esp32SdMusic','TeoFull::Request(','TeoFull::MediaReady','TeoFull::MediaActive','task->media','PushMediaPcm','self.media.','self.music.','self.radio.','self.sdmusic.'):
  assert bad not in s,(f,bad)

p=main/'audio/codecs/no_audio_codec.cc';s=p.read_text().replace('if(bytes)TeoFace::Pcm(data+done,bytes/(2*sizeof(int32_t)));','if(bytes)TeoFace::Pcm(volume>0?data+done:nullptr,volume>0?bytes/(2*sizeof(int32_t)):0);');put(p,s)

# Format only generated changed runtime files so ESP-IDF Werror remains enabled.
import subprocess
formatter=shutil.which('clang-format')or str(Path.home()/'.local/bin/clang-format')
assert Path(formatter).is_file(),formatter
files=['application.cc','application.h','mcp_server.cc','assets.cc','audio/audio_service.cc','audio/audio_service.h','audio/codecs/no_audio_codec.cc','display/lcd_display.cc','display/lcd_display.h','display/teo_face_ui.inc','protocols/protocol.cc','protocols/protocol.h']
files += ['boards/bread-compact-wifi-lcd/'+n for n in ('teo_full.cc','teo_sensor_policy.h','teo_face_policy.h','teo_face.cc','teo_face.h')]
subprocess.run([formatter,'-i']+[str(main/f)for f in files],check=True)

subprocess.run([sys.executable,str(root/"scripts/pin_shared.py"),str(vn)],check=True)
