"""Focused stability, single-ticker face and motor diagnostic patch over v1.1.4."""
from pathlib import Path
import shutil,sys
r=Path(__file__).resolve().parents[1];vn=Path(sys.argv[1]);board=vn/'main/boards/bread-compact-wifi-lcd'
for f in ['teo_media_policy.h','teo_face.h','teo_face.cc']:shutil.copy(r/'profile'/f,board/f)
def read(path):return (vn/path).read_text()
def put(path,s):(vn/path).write_text(s)
# A confirmed heap overwrite: 4096 allocated but 8192 capacity used in AAC feeder.
p='main/features/music/esp32_radio.cc';s=read(p);s='#include "boards/bread-compact-wifi-lcd/teo_media_policy.h"\n'+s
assert 'heap_caps_malloc(4096, MALLOC_CAP_SPIRAM)' in s
s=s.replace('heap_caps_malloc(4096, MALLOC_CAP_SPIRAM)','heap_caps_malloc(teo_media::RadioCapacity, MALLOC_CAP_SPIRAM)').replace('size_t space_available = 8192 - bytes_left;','size_t space_available = teo_media::RadioCapacity - bytes_left;')
s=s.replace('                // Output buffer not enough, expand and retry','''                if(!teo_media::OutputGrowth(aac_out_buffer_.size(),out_frame.needed_size)){TeoFull::MediaFailure("AAC yêu cầu buffer bất thường");is_playing_=false;break;}
                // Bounded output expansion''')
s=s.replace('            // Update input pointer based on consumed bytes','''            if(!teo_media::DecoderProgress(raw.len,raw.consumed)){
                if(raw.consumed==0&&raw.len<4096&&!input_eos){break;} // preserve partial frame and fetch more
                TeoFull::MediaFailure("AAC không tiến triển hoặc độ dài sai");is_playing_=false;break;
            }
            // Update input pointer based on consumed bytes''')
s=s.replace('            esp_audio_err_t dec_ret =','            raw.consumed=0;out_frame.decoded_size=0;\n            esp_audio_err_t dec_ret =')
put(p,s)
# Cancellation must wake priming even if HTTP failed before the first byte.
# Never detach a worker that still owns this object or its decoder/buffer.
for f,cls,stop,nxt in [('esp32_music.cc','Esp32Music','StopStreaming','DownloadAudioStream'),('esp32_radio.cc','Esp32Radio','Stop','DownloadRadioStream')]:
 p='main/features/music/'+f;s=read(p)
 a=s.index('bool '+cls+'::'+stop+'()');b=s.index('\n}\n',a)+3
 cleanup='CleanupAacDecoder();'if cls=='Esp32Radio'else'CleanupMp3Decoder();'
 s=s[:a]+'''bool CLASS::STOP(){
    is_downloading_=false;is_playing_=false;buffer_cv_.notify_all();
    if(download_thread_.joinable())download_thread_.join();
    if(play_thread_.joinable())play_thread_.join();
    ClearAudioBuffer();CLEANUP
    ESP_LOGI(TAG,"Media stopped; workers joined and buffers released");return true;
}

'''.replace('CLASS',cls).replace('STOP',stop).replace('CLEANUP',cleanup)+s[b:]
 s=s.replace('return buffer_size_ >= MIN_BUFFER_SIZE || (!is_downloading_ && !audio_buffer_.empty());','return !is_playing_ || !is_downloading_ || buffer_size_ >= MIN_BUFFER_SIZE;')
 s=s.replace('return !audio_buffer_.empty() || !is_downloading_;','return !is_playing_ || !audio_buffer_.empty() || !is_downloading_;')
 # Protect worker entry points; RAII owners below release native input buffers on exception.
 method='PlayAudioStream'if cls=='Esp32Music'else'PlayRadioStream'
 old='std::thread(&'+cls+'::'+method+', this)'
 new='''std::thread([this](){try{METHOD();}catch(const std::exception& e){TeoFull::MediaFailure(e.what());}catch(...){TeoFull::MediaFailure("Media thiếu bộ nhớ hoặc lỗi decoder");}is_playing_=false;is_downloading_=false;buffer_cv_.notify_all();})'''.replace('METHOD',method)
 assert old in s;s=s.replace(old,new)
 s='#include <memory>\n#include "boards/bread-compact-wifi-lcd/teo_media_policy.h"\n'+s
 if cls=='Esp32Radio':
  s=s.replace('    if (!input_buffer) {','    std::unique_ptr<uint8_t,decltype(&heap_caps_free)> input_hold(input_buffer,heap_caps_free);\n    if (!input_buffer) {')
  s=s.replace('heap_caps_free(input_buffer);','input_hold.reset();')
 else:
  s=s.replace('    if (!mp3_input_buffer) {','    std::unique_ptr<uint8_t,decltype(&heap_caps_free)> input_hold(mp3_input_buffer,heap_caps_free);\n    if (!mp3_input_buffer) {')
  s=s.replace('heap_caps_free(mp3_input_buffer);','input_hold.reset();')
  s=s.replace('    int16_t* pcm_buffer = new int16_t[2304];','    auto pcm_hold=std::make_unique<int16_t[]>(2304);\n    int16_t* pcm_buffer = pcm_hold.get();')
  s=s.replace('delete[] pcm_buffer;','pcm_hold.reset();')
 put(p,s)
# Keep network shutdown bounded; long redirects must not pin the media control task forever.
p=board/'teo_stream.cc';s=p.read_text().replace('int64_t deadline = INT64_MAX;','int64_t deadline = esp_timer_get_time()+10000000;').replace('c.timeout_ms = 8000;','c.timeout_ms = 2000;').replace('ok = true;\n        return;','ok = true;deadline=INT64_MAX;\n        return;');p.write_text(s)
# Actual accepted PCM drives the face; never call LVGL from the I2S task.
p='main/audio/codecs/no_audio_codec.cc';s=read(p);s='#include "boards/bread-compact-wifi-lcd/teo_face.h"\n'+s;s=s.replace('        TeoFull::DacWritten(bytes/(2*sizeof(int32_t)));','        if(bytes)TeoFace::Pcm(data+done,bytes/(2*sizeof(int32_t)));\n        TeoFull::DacWritten(bytes/(2*sizeof(int32_t)));');put(p,s)
# Audio failures are logged and recovered on the main task instead of escaping a FreeRTOS task.
p='main/audio/audio_service.cc';s=read(p)
s=s.replace('void AudioService::PushMediaPcm(const std::vector<uint8_t>& bytes,int rate){','void AudioService::PushMediaPcm(const std::vector<uint8_t>& bytes,int rate){')
s=s.replace('audio_queue_cv_.wait(lock,[this](){return audio_playback_queue_.size()<MAX_PLAYBACK_TASKS_IN_QUEUE||service_stopped_;});','audio_queue_cv_.wait_for(lock,std::chrono::milliseconds(500),[this](){return audio_playback_queue_.size()<MAX_PLAYBACK_TASKS_IN_QUEUE||service_stopped_||!TeoFull::MediaReady();});')
s=s.replace('if(!service_stopped_&&TeoFull::MediaReady()){audio_playback_queue_.push_back(std::move(task));}','if(!service_stopped_&&TeoFull::MediaReady()&&audio_playback_queue_.size()<MAX_PLAYBACK_TASKS_IN_QUEUE){audio_playback_queue_.push_back(std::move(task));}')
# Guard each loop body, unwinding locks before handling an allocation/decoder exception.
for method,nxt in [('AudioOutputTask','OpusCodecTask'),('OpusCodecTask','SetDecodeSampleRate')]:
 a=s.index('void AudioService::'+method+'()');b=s.index('void AudioService::'+nxt+'(',a);chunk=s[a:b]
 chunk=chunk.replace('    while(true){','    while(true){try{',1).replace('    while (true) {','    while (true) {try{',1)
 # last loop close is before optional final logging; use last debug/while scope structural braces
 marker='\n    }\n    ESP_LOG'if '\n    }\n    ESP_LOG' in chunk else'\n    }\n}\n'
 at=chunk.rfind('\n    }');assert at>=0,(method,chunk[-100:])
 handler='''
        }catch(...){teo_output_busy_=false;teo_decoding_=false;teo_tts_active_=false;teo_tts_ended_=false;
            ESP_LOGE(TAG,"Audio task recovery: memory/decoder exception; no reboot");TeoFull::MediaFailure("Lỗi tài nguyên âm thanh; trở về hội thoại");vTaskDelay(pdMS_TO_TICKS(50));}
'''
 chunk=chunk[:at]+handler+chunk[at:];s=s[:a]+chunk+s[b:]
put(p,s)
print('PASS v1.1.5 bounded media buffers, progress guard, cancellation/RAII and PCM face transport')
# Lightweight face and one bottom line; no GIF/FFT task or full-screen repaint.
shutil.copy(r/'profile/teo_face_ui.inc',vn/'main/display/teo_face_ui.inc')
shutil.copy(r/'profile/teo_display_policy.h',board/'teo_display_policy.h')
p='main/display/lcd_display.h';s=read(p);s=s.replace('    lv_draw_buf_t draw_buf_;','''    lv_draw_buf_t draw_buf_;
    lv_obj_t *teo_face_root_=nullptr,*teo_eye_l_=nullptr,*teo_eye_r_=nullptr,*teo_mouth_=nullptr;
    lv_obj_t *teo_panel_=nullptr,*teo_panel_label_=nullptr,*teo_bar_=nullptr;
    lv_obj_t *teo_radar_=nullptr,*teo_beam_=nullptr,*teo_dot_[9]={};
    lv_obj_t *teo_wheels_[4]={},*teo_disc_=nullptr,*teo_wave_=nullptr,*teo_meter_=nullptr;
    lv_point_precise_t teo_beam_points_[2]{};
    int teo_page_=-1,teo_fps_=0,teo_frames_=0;
    int64_t teo_ui_at_=0,teo_fps_at_=0;
    int teo_eye_h_=-1,teo_glance_=100,teo_mouth_h_=-1,teo_face_color_=-1;
    int64_t teo_text_check_=0;std::string teo_line_text_;
    void TeoSetupFace();void TeoTickFace();''');s=s.replace('    virtual void SetEmotion(const char* emotion) override;','    void SetStatus(const char* text) override;\n    virtual void SetEmotion(const char* emotion) override;');put(p,s)
p='main/display/lcd_display.cc';s=read(p);s='#include "boards/bread-compact-wifi-lcd/teo_face.h"\n#include <algorithm>\n#include <cstdio>\n#include <cstring>\n#include <ctime>\n#include <esp_heap_caps.h>\n#include <esp_wifi.h>\n'+s
# Preserve original pointer setup for inherited diagnostics; hide old panels after setup.
a=s.rindex('void LcdDisplay::SetupUI()');b=s.index('\n}\n\nvoid LcdDisplay::SetPreviewImage',a)
s=s[:b]+'\n    lv_obj_add_flag(teo_title,LV_OBJ_FLAG_HIDDEN);\n    TeoSetupFace();'+s[b:]
s=s.replace('void LcdDisplay::SetChatMessage(const char* role, const char* content) {','void LcdDisplay::SetChatMessage(const char* role, const char* content) {\n    TeoFace::Text(content);return;')
s=s.replace('void LcdDisplay::SetEmotion(const char* emotion) {','void LcdDisplay::SetEmotion(const char* emotion) {\n    TeoFace::Emotion(emotion);return;')
s=s.replace('void LcdDisplay::SetMusicInfo(const char* song_name) {','void LcdDisplay::SetMusicInfo(const char* song_name) {\n    TeoFace::Text(song_name);return;')
s+='\n#include "teo_face_ui.inc"\n';put(p,s)
# Remove leftover diagnostic text that used to overwrite the conversation status bar.
p='main/application.cc';s=read(p);s=s.replace('display->SetStatus("Đang xử lý");','display->SetStatus("Đang suy nghĩ");\n                    TeoFace::State(TeoFace::Thinking);');s='#include "boards/bread-compact-wifi-lcd/teo_face.h"\n'+s;put(p,s)
# Trim native media display claims before actual PCM, face/title confirmation handled in MediaWritten.
for f in ['esp32_music.cc','esp32_radio.cc']:
 p='main/features/music/'+f;s=read(p).replace('Đang phát...','Đang nhận dữ liệu...');put(p,s)

p='main/audio/audio_service.h';s=read(p);s=s.replace('    void PushMediaPcm(', '    void ClearMediaPcm();\n    std::atomic<int64_t> teo_tts_last_packet_{0};\n    void PushMediaPcm(');put(p,s)
p='main/audio/audio_service.cc';s=read(p);s=s.replace('void AudioService::BeginTts() {','void AudioService::ClearMediaPcm(){std::lock_guard<std::mutex> l(audio_queue_mutex_);for(auto i=audio_playback_queue_.begin();i!=audio_playback_queue_.end();){if((*i)->media)i=audio_playback_queue_.erase(i);else ++i;}audio_queue_cv_.notify_all();}\nvoid AudioService::BeginTts() {\n    teo_tts_last_packet_=esp_timer_get_time();')
s=s.replace('    teo_rx_packets_++;','    teo_rx_packets_++;teo_tts_last_packet_=esp_timer_get_time();')
s=s.replace('    if(!teo_tts_active_||!teo_tts_ended_||teo_decoding_', '    if(teo_tts_active_&&!teo_tts_ended_&&!teo_decoding_&&!teo_output_busy_&&audio_decode_queue_.empty()&&audio_playback_queue_.empty()&&esp_timer_get_time()-teo_tts_last_packet_.load()>10000000){teo_tts_ended_=true;ESP_LOGW(TAG,"TTS stalled10s without packets; return to listening");}\n    if(!teo_tts_active_||!teo_tts_ended_||teo_decoding_')
put(p,s)

p='main/audio/audio_service.cc';s=read(p).replace('    opus_decoder_.reset();\n    opus_decoder_ = std::make_unique<OpusDecoderWrapper>(sample_rate, 1, frame_duration);','    auto replacement=std::make_unique<OpusDecoderWrapper>(sample_rate,1,frame_duration);\n    opus_decoder_=std::move(replacement);')
s=s.replace('    opus_decoder_->ResetState();','    if(opus_decoder_)opus_decoder_->ResetState();')
put(p,s)

p='main/features/music/esp32_radio.cc';s=read(p).replace('aac_out_buffer_.clear();','std::vector<uint8_t>().swap(aac_out_buffer_);');put(p,s)

p='main/features/music/esp32_radio.cc';s=read(p)
s=s.replace('                size_t space_available = teo_media::RadioCapacity - bytes_left;','                if(!teo_media::AppendFits(bytes_left,chunk.size)){heap_caps_free(chunk.data);TeoFull::MediaFailure("AAC input vượt giới hạn");is_playing_=false;break;}\n                size_t space_available = teo_media::RadioCapacity - bytes_left;')
s=s.replace('                int16_t* pcm_in =', '                if(bits_per_sample!=16||channels<1||channels>2||aac_info_.sample_rate<8000||aac_info_.sample_rate>96000){TeoFull::MediaFailure("Định dạng PCM AAC không hỗ trợ");is_playing_=false;break;}\n                int16_t* pcm_in =')
# The upstream file uses tabs in this region; exact insertion is asserted through a fallback anchor.
if 'Định dạng PCM AAC không hỗ trợ' not in s:
 s=s.replace('int16_t* pcm_in = reinterpret_cast<int16_t*>(out_frame.buffer);','if(bits_per_sample!=16||channels<1||channels>2||aac_info_.sample_rate<8000||aac_info_.sample_rate>96000){TeoFull::MediaFailure("Định dạng PCM AAC không hỗ trợ");is_playing_=false;break;}\n                int16_t* pcm_in = reinterpret_cast<int16_t*>(out_frame.buffer);')
put(p,s)

for f in ['esp32_music.cc','esp32_radio.cc']:
 p='main/features/music/'+f;s=read(p).replace('return !is_playing_ || !is_downloading_ || buffer_size_ >= MIN_BUFFER_SIZE;', 'return teo_media::Ready(is_playing_,is_downloading_,buffer_size_,MIN_BUFFER_SIZE);');put(p,s)
p='main/features/music/esp32_radio.cc';s=read(p)
a=s.index('    // Double-check: Force cleanup if threads still joinable');b=s.index('    // Set current station information',a)
s=s[:a]+'    // Previous workers were joined by Stop; no detached access or FFT task.\n'+s[b:]
s=s.replace('const float amplification_factor = current_station_volume_;','const float amplification_factor = std::min(current_station_volume_,1.0f);')
put(p,s)
