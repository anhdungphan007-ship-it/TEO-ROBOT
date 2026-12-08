"""Narrow full-function hooks after the inherited v1.1.3 preparation."""
from pathlib import Path
import shutil,sys
root=Path(__file__).resolve().parents[1];vn=Path(sys.argv[1]);board='main/boards/bread-compact-wifi-lcd'
def edit(path,old,new,count=1):
 p=vn/path;s=p.read_text();assert s.count(old)==count,(path,old[:70],s.count(old));p.write_text(s.replace(old,new))
for n in ['teo_full.h','teo_full.cc','teo_full_policy.h','teo_stream.h','teo_stream.cc','teo_stream_policy.h']:shutil.copy(root/'profile'/n,vn/board/n)
for path in ['main/application.cc','main/audio/audio_service.cc','main/audio/codecs/no_audio_codec.cc','main/features/music/esp32_music.cc','main/features/music/esp32_radio.cc']:
 p=vn/path;p.write_text('#include "boards/bread-compact-wifi-lcd/teo_full.h"\n'+p.read_text())
edit(board+'/compact_wifi_board_lcd.cc','#include "teo_motor.h"','#include "teo_motor.h"\n#include "teo_full.h"')
edit(board+'/compact_wifi_board_lcd.cc','        TeoOta::RegisterTools();','        TeoOta::RegisterTools();\n        TeoFull::RegisterTools();')
edit('main/application.cc','    TeoOta::Init();','    TeoOta::Init();\n    TeoFull::Init();')
edit('main/application.cc','    device_state_ = state;','    device_state_ = state;\n    TeoFull::StateChanged(state);')
edit('main/application.cc','if (teo_ready_ && protocol_ && !TeoAudio::Busy() && !TeoOta::Busy() && device_state_ == kDeviceStateIdle && teo_now >= teo_retry_at_)','if (teo_ready_ && protocol_ && !TeoAudio::Busy() && !TeoOta::Busy() && !TeoFull::Halted() && device_state_ == kDeviceStateIdle && teo_now >= teo_retry_at_)')
# Keep microphone capturing while listening/music; physical button pauses media first.
edit('main/application.cc','SetListeningMode(kListeningModeManualStop);','SetListeningMode(kListeningModeAutoStop);',count=2)
p=vn/'main/application.cc';s=p.read_text();a=s.index('    // Stop music playback when transitioning');b=s.index('    switch (state)',a);s=s[:a]+'    // Unified PCM output owns media/AI arbitration.\n'+s[b:]
a=s.index('void Application::AddAudioData(');b=s.index('\n}',a)+2
s=s[:a]+'''void Application::AddAudioData(AudioStreamPacket&& packet) {
    audio_service_.PushMediaPcm(packet.payload,packet.sample_rate);
}'''+s[b:]
s=s.replace('void Application::CheckAssetsVersion() {','void Application::CheckAssetsVersion() {\n    Assets::GetInstance().Apply();\n    return; // Assets embedded in signed app; never write data inside6MB slot.\n')
p.write_text(s)
# Embedded assets/model are carried inside app; no partition write/read at A20000.
edit('main/CMakeLists.txt','EMBED_TXTFILES "teo_ota_public.pem"','EMBED_TXTFILES "teo_ota_public.pem"\n                    EMBED_FILES "teo_assets.bin"')
p=vn/'main/assets.cc';s=p.read_text();a=s.index('bool Assets::InitializePartition()');b=s.index('bool Assets::Apply()',a)
s=s[:a]+'''extern const char teo_assets_start[] asm("_binary_teo_assets_bin_start");
extern const char teo_assets_end[] asm("_binary_teo_assets_bin_end");
bool Assets::InitializePartition() {
 partition_valid_=false;checksum_valid_=false;assets_.clear();mmap_root_=teo_assets_start;
 size_t total=teo_assets_end-teo_assets_start;if(total<12)return false;
 uint32_t count=0,sum=0,len=0;memcpy(&count,mmap_root_,4);memcpy(&sum,mmap_root_+4,4);memcpy(&len,mmap_root_+8,4);
 if(count>128||len>total-12||12+count*sizeof(mmap_assets_table)>total||CalculateChecksum(mmap_root_+12,len)!=sum)return false;
 for(uint32_t i=0;i<count;i++){
  auto item=reinterpret_cast<const mmap_assets_table*>(mmap_root_+12+i*sizeof(mmap_assets_table));
  size_t offset=12+sizeof(mmap_assets_table)*count+item->asset_offset;
  if(strnlen(item->asset_name,32)==32||offset>total||item->asset_size+2>total-offset)return false;
  assets_[item->asset_name]=Asset{item->asset_size,offset};
 }
 partition_valid_=true;checksum_valid_=true;ESP_LOGI(TAG,"Using assets/model embedded in signed APP, no separate partition");return true;
}

'''+s[b:];s=s.replace('#include <esp_log.h>','#include <esp_log.h>\n#include <cstring>');s=s.replace('bool Assets::Download(std::string url, std::function<void(int progress, size_t speed)> progress_callback) {','bool Assets::Download(std::string url, std::function<void(int progress, size_t speed)> progress_callback) {\n return false; // App-only signed OTA owns embedded assets.\n');p.write_text(s)
# Fix PCM transport: resample in one queue, never move an empty upsample buffer.
edit('main/audio/audio_service.h','    uint32_t timestamp;','    uint32_t timestamp;\n    bool media=false;',count=1)
edit('main/audio/audio_service.h','    void ResetDecoder();','    void PushMediaPcm(const std::vector<uint8_t>& bytes,int rate);\n    void ResetDecoder();')
edit('main/audio/audio_service.h','    std::mutex teo_decoder_mutex_;','    std::mutex teo_decoder_mutex_;\n    std::mutex teo_media_mutex_;\n    OpusResampler teo_media_resampler_;\n    int teo_media_rate_=0;')
p=vn/'main/audio/audio_service.cc';s=p.read_text();a=s.index('void AudioService::BeginTts()')
s=s[:a]+'''void AudioService::PushMediaPcm(const std::vector<uint8_t>& bytes,int rate){
 if(!TeoFull::MediaReady()||bytes.empty()||bytes.size()%2||rate<8000||rate>96000)return;
 std::lock_guard<std::mutex> resample_lock(teo_media_mutex_);
 std::vector<int16_t> pcm(bytes.size()/2);memcpy(pcm.data(),bytes.data(),bytes.size());
 if(rate!=codec_->output_sample_rate()){
  if(teo_media_rate_!=rate){teo_media_resampler_.Configure(rate,codec_->output_sample_rate());teo_media_rate_=rate;}
  std::vector<int16_t> result(teo_media_resampler_.GetOutputSamples(pcm.size()));
  teo_media_resampler_.Process(pcm.data(),pcm.size(),result.data());pcm=std::move(result);
 }
 auto task=std::make_unique<AudioTask>();task->type=kAudioTaskTypeDecodeToPlaybackQueue;task->media=true;task->timestamp=0;task->pcm=std::move(pcm);
 std::unique_lock<std::mutex> lock(audio_queue_mutex_);
 audio_queue_cv_.wait(lock,[this](){return audio_playback_queue_.size()<MAX_PLAYBACK_TASKS_IN_QUEUE||service_stopped_;});
 if(!service_stopped_&&TeoFull::MediaReady()){audio_playback_queue_.push_back(std::move(task));}
 audio_queue_cv_.notify_all();
}
''' +s[a:]
s=s.replace('        if(!TeoAudio::Busy())codec_->OutputData(task->pcm);','''        if(!TeoAudio::Busy()&&(!task->media||TeoFull::MediaReady())){
            auto before=TeoFull::DacCount();codec_->OutputData(task->pcm);
            if(task->media)TeoFull::MediaWritten(TeoFull::DacCount()-before);
        }''')
p.write_text(s)
edit('main/audio/codecs/no_audio_codec.cc','        done+=bytes/(2*sizeof(int32_t));','        TeoFull::DacWritten(bytes/(2*sizeof(int32_t)));\n        done+=bytes/(2*sizeof(int32_t));')
# Media sources must not fight always-listening state or stop on a state transition.
for path,marker in [('main/features/music/esp32_music.cc','        // Start FFT only once'),('main/features/music/esp32_radio.cc','\t\t// Display radio station name')]:
 p=vn/path;s=p.read_text();a=s.index('    while (is_playing_) {',s.index('void Esp32Music::PlayAudioStream' if 'esp32_music.cc' in path else 'void Esp32Radio::PlayRadioStream'));b=s.index(marker,a);s=s[:a]+'''    while(is_playing_){
        if(!TeoFull::MediaReady()){vTaskDelay(pdMS_TO_TICKS(20));continue;}
        auto& app=Application::GetInstance();
'''+s[b:];s=s.replace('codec->SetOutputSampleRate(-1)','true /* output stays fixed; resampler owns rates */');s=s.replace('display_mode_(DISPLAY_MODE_SPECTRUM)','display_mode_(DISPLAY_MODE_LYRICS)' if 'esp32_music.cc' in path else 'display_mode_(DISPLAY_MODE_INFO)') if 'esp32_music.cc' in path else s;p.write_text(s)
# Search only uploader-declared public-domain audio, no Xiaozhi credentials sent to third parties.
p=vn/'main/features/music/esp32_music.cc';s=p.read_text();a=s.index('bool Esp32Music::Download(');b=s.index('std::string Esp32Music::GetDownloadResult()',a)
s=s[:a]+'''bool Esp32Music::Download(const std::string& song_name,const std::string& artist_name){
 try{current_song_name_=song_name;title_name_=song_name;artist_name_=artist_name;
 current_music_url_=TeoFull::FindMusic(song_name,artist_name);last_downloaded_data_="Public-domain source; PCM not yet confirmed";
 return StartStreaming(current_music_url_);}catch(const std::exception& e){ESP_LOGE(TAG,"Music search: %s",e.what());return false;}
}

'''+s[b:];s=s.replace('    add_auth_headers(http.get());','    // No account/device credentials on public media requests.');p.write_text(s)
# Existing native MCP tools now queue media requests and return truthful pending state.
p=vn/'main/mcp_server.cc';s=p.read_text();s='#include "boards/bread-compact-wifi-lcd/teo_full.h"\n'+s
a=s.index('                     if (!music->Download(song_name, artist_name))');b=s.index('                 });',a);s=s[:a]+'''                     TeoFull::Request("music",song_name+" "+artist_name);
                     return TeoFull::Status();
'''+s[b:]
a=s.index('                    if (!radio->PlayStation(station_name))');b=s.index('                });',a);s=s[:a]+'''                    TeoFull::Request("radio",station_name);return TeoFull::Status();
'''+s[b:]
# Do not claim play_url has produced sound just because a thread was started.
s=s.replace('const bool teo_movement = tool_name == "self.motor.execute";', 'const bool teo_movement = false; // Movement validated and executed locally at fresh STT; tool only reports status.')
s=s.replace('Radio stream started playing','Request accepted; PCM output not yet verified').replace('Radio station ','Radio request ')
p.write_text(s)
print('PASS6MB embedded assets, unified resampled PCM, media/button/sensor hooks; offline wakeword/AEC not claimed')

# Official VOV AAC HLS, with bounded playlist/TS demux before the existing AAC decoder.
p=vn/'main/features/music/esp32_radio.cc';s=p.read_text();s='#include "boards/bread-compact-wifi-lcd/teo_stream.h"\n'+s
s=s.replace('https://stream.vovmedia.vn/vov-1','https://str.vov.gov.vn/vovlive/vov1vov5Vietnamese.sdp_aac/playlist.m3u8').replace('https://stream.vovmedia.vn/vov-2','https://str.vov.gov.vn/vovlive/vov2.sdp_aac/playlist.m3u8').replace('https://stream.vovmedia.vn/vov-3','https://str.vov.gov.vn/vovlive/vov3.sdp_aac/playlist.m3u8')
s=s.replace('display_mode_(DISPLAY_MODE_SPECTRUM)','display_mode_(DISPLAY_MODE_INFO)')
a=s.index('void Esp32Radio::DownloadRadioStream(');start=s.index('{',a)+1
s=s[:start]+'''
    if(radio_url.find(".m3u8")!=std::string::npos){
      try{TeoStream::Hls(radio_url,[this](const uint8_t* data,size_t n){
       auto copy=static_cast<uint8_t*>(heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));if(!copy)return false;memcpy(copy,data,n);
       std::unique_lock<std::mutex> lock(buffer_mutex_);buffer_cv_.wait(lock,[this](){return buffer_size_<MAX_BUFFER_SIZE||!is_downloading_||!is_playing_;});
       if(!is_downloading_||!is_playing_){heap_caps_free(copy);return false;}audio_buffer_.push(RadioAudioChunk(copy,n));buffer_size_+=n;buffer_cv_.notify_one();return true;
      },[this](){return is_downloading_&&is_playing_;});}catch(const std::exception& e){ESP_LOGE(TAG,"HLS: %s",e.what());TeoFull::MediaFailure(e.what());}
      is_downloading_=false;buffer_cv_.notify_all();return;
    }
'''+s[start:];p.write_text(s)

# Queue URL/stop operations off the main loop, and set playing before download can run.
p=vn/'main/mcp_server.cc';s=p.read_text();a=s.index('                    if (!radio->PlayUrl(url, name))');b=s.index('                });',a)
s=s[:a]+'                    TeoFull::Request("url",url);return TeoFull::Status();\n'+s[b:]
a=s.index('                    if (!radio->Stop())');b=s.index('                });',a)
s=s[:a]+'                    TeoFull::Request("stop");return TeoFull::Status();\n'+s[b:];p.write_text(s)
p=vn/'main/features/music/esp32_radio.cc';s=p.read_text().replace('    // Start download thread\n    is_downloading_ = true;', '    // Set both flags before either worker runs.\n    is_playing_ = true;\n    is_downloading_ = true;');p.write_text(s)
# Use the same bounded, certificate-verified client for all media redirects too.
for filename,cls,method,nextmethod,chunk in [('esp32_music.cc','Esp32Music','DownloadAudioStream','PlayAudioStream','AudioChunk'),('esp32_radio.cc','Esp32Radio','DownloadRadioStream','PlayRadioStream','RadioAudioChunk')]:
 p=vn/'main/features/music'/filename;s=p.read_text();s='#include "boards/bread-compact-wifi-lcd/teo_stream.h"\n'+s
 a=s.index('void '+cls+'::'+method+'(');b=s.index('void '+cls+'::'+nextmethod+'(',a)
 arg='music_url'if cls=='Esp32Music'else'radio_url'
 body='''void CLASS::METHOD(const std::string &ARG) {
  try {
    auto sink = [this](const uint8_t *data, size_t n) {
      auto copy = static_cast<uint8_t *>(
          heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
      if (!copy)
        return false;
      memcpy(copy, data, n);
      std::unique_lock<std::mutex> lock(buffer_mutex_);
      buffer_cv_.wait(lock, [this]() {
        return buffer_size_ < MAX_BUFFER_SIZE || !is_downloading_ ||
               !is_playing_;
      });
      if (!is_downloading_ || !is_playing_) {
        heap_caps_free(copy);
        return false;
      }
      audio_buffer_.push(CHUNK(copy, n));
      buffer_size_ += n;
      buffer_cv_.notify_all();
      return true;
    };
    auto active = [this]() { return is_downloading_ && is_playing_; };
    if (ARG.find(".m3u8") != std::string::npos)
      TeoStream::Hls(ARG, sink, active);
    else
      TeoStream::Bytes(ARG, sink, active);
  } catch (const std::exception &e) {
    ESP_LOGE(TAG, "Media HTTPS: %s", e.what());
    TeoFull::MediaFailure(e.what());
  } catch (...) {
    TeoFull::MediaFailure("Không đủ bộ nhớ tải media");
  }
  is_downloading_ = false;
  buffer_cv_.notify_all();
}
'''.replace('CLASS',cls).replace('METHOD',method).replace('ARG',arg).replace('CHUNK',chunk)
 s=s[:a]+body+s[b:]
 s=s.replace('cfg.stack_size = 1024 * 3;', 'cfg.stack_size = 8192;').replace('cfg.stack_size = 1024 * 3 + 512;', 'cfg.stack_size = 8192;')
 s=s.replace('    // Start the download thread\n    is_downloading_ = true;', '    // Flags established before download thread.\n    is_playing_ = true;\n    is_downloading_ = true;')
 p.write_text(s)

p=vn/'main/features/music/esp32_radio.cc';s=p.read_text().replace('ESP_LOGE(TAG, "AAC decode error: %d", dec_ret);','ESP_LOGE(TAG, "AAC decode error: %d", dec_ret); TeoFull::MediaFailure("Giải mã AAC thất bại; xem Serial log");');p.write_text(s)

p=vn/'main/display/lcd_display.cc';s=p.read_text();s='#include "boards/bread-compact-wifi-lcd/teo_full.h"\n'+s
s=s.replace('lv_obj_set_size(teo_motor_label_, width_, 32);','lv_obj_set_size(teo_motor_label_, width_, 48);')
s=s.replace('if (second != std::string::npos) text.resize(second);','if (second != std::string::npos) text.resize(second);\n        if(!TeoOta::Busy())text+="\\n"+TeoFull::Status();')
p.write_text(s)
