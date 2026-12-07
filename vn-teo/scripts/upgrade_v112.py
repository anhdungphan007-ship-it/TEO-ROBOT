"""Guarded native v1.1.2 Public OTA / TTS transport patch, after v1.1.1."""
from pathlib import Path
import shutil,sys
root=Path(__file__).resolve().parents[1];vn=Path(sys.argv[1]);board='main/boards/bread-compact-wifi-lcd'
def edit(path,old,new,count=1):
 p=vn/path;s=p.read_text();assert s.count(old)==count,(path,old,s.count(old));p.write_text(s.replace(old,new))
for name in ['teo_ota.cc','teo_public_policy.h','teo_http_policy.h']:shutil.copy(root/'profile'/name,vn/board/name)
version=(root/'profile/VERSION').read_text().strip()
edit('CMakeLists.txt','set(PROJECT_VER "1.1.1")',f'set(PROJECT_VER "{version}")')
# Only the signed client may validate the boot, after the health window.
edit('main/application.cc','        ota.MarkCurrentVersionValid();','        // Signed TEO client validates after its 60-second health window.')
for path in ['main/application.cc','main/display/lcd_display.cc']:
 p=vn/path;p.write_text(p.read_text().replace('TÈO AI v1.1.1','TÈO AI v'+version))
edit('main/audio/audio_service.h','#include <memory>','#include <memory>\n#include <atomic>\n#include "boards/bread-compact-wifi-lcd/teo_public_policy.h"')
edit('main/audio/audio_service.h','#define MAX_PLAYBACK_TASKS_IN_QUEUE 2','#define MAX_PLAYBACK_TASKS_IN_QUEUE 12')
edit('main/audio/audio_service.h','    void ResetDecoder();','''    void ResetDecoder();
    void BeginTts();
    void FinishTts() { teo_tts_ended_=true; audio_queue_cv_.notify_all(); }
    bool TtsActive() const { return teo_tts_active_.load(); }
    bool TtsDrained();
    std::string TransportStatus();''')
edit('main/audio/audio_service.h','    std::mutex audio_queue_mutex_;','''    std::atomic<bool> teo_tts_active_{false},teo_tts_ended_{false},teo_output_busy_{false},teo_decoding_{false};
    std::atomic<unsigned> teo_generation_{0};
    std::atomic<unsigned> teo_drops_{0},teo_rx_packets_{0},teo_high_ms_{0};
    std::mutex teo_decoder_mutex_;
    teo_public::Jitter teo_jitter_;
    std::mutex audio_queue_mutex_;''')
# Queue backpressure rather than dropping short network bursts; priming uses actual PCM duration.
p=vn/'main/audio/audio_service.cc';s=p.read_text()
a=s.index('void AudioService::AudioOutputTask() {');b=s.index('void AudioService::OpusCodecTask()',a)
s=s[:a]+'''void AudioService::BeginTts() {
    ResetDecoder();
    { std::lock_guard<std::mutex> lock(audio_queue_mutex_); teo_jitter_.Reset(); }
    teo_tts_ended_=false;teo_tts_active_=true;
}
bool AudioService::TtsDrained(){
    std::lock_guard<std::mutex> lock(audio_queue_mutex_);
    if(!teo_tts_active_||!teo_tts_ended_||teo_decoding_||teo_output_busy_||!audio_decode_queue_.empty()||!audio_playback_queue_.empty())return false;
    teo_tts_active_=false;teo_tts_ended_=false;return true;
}
std::string AudioService::TransportStatus(){
    std::lock_guard<std::mutex> lock(audio_queue_mutex_);
    return "TTS nhận:"+std::to_string(teo_rx_packets_.load())+" drop:"+std::to_string(teo_drops_.load())+" starvation:"+std::to_string(teo_jitter_.underruns)+" queue max:"+std::to_string(teo_high_ms_.load())+"ms; jitter360ms, timeout500ms";
}
void AudioService::AudioOutputTask(){
    while(true){
        std::unique_lock<std::mutex> lock(audio_queue_mutex_);
        if(audio_playback_queue_.empty()&&teo_tts_active_&&!teo_tts_ended_)teo_jitter_.Starved();
        audio_queue_cv_.wait(lock,[this](){return !audio_playback_queue_.empty()||service_stopped_;});
        if(service_stopped_)break;
        if(teo_tts_active_){
            int ms=0;for(auto& queued:audio_playback_queue_)ms+=queued->pcm.size()*1000/codec_->output_sample_rate();
            teo_high_ms_=std::max<unsigned>(teo_high_ms_.load(),ms);
            if(!teo_jitter_.Ready(ms,teo_tts_ended_,esp_timer_get_time()/1000)){
                audio_queue_cv_.wait_for(lock,std::chrono::milliseconds(20));continue;
            }
        }
        auto task=std::move(audio_playback_queue_.front());audio_playback_queue_.pop_front();
        teo_output_busy_=true;audio_queue_cv_.notify_all();lock.unlock();
        if(!codec_->output_enabled()){esp_timer_stop(audio_power_timer_);esp_timer_start_periodic(audio_power_timer_,AUDIO_POWER_CHECK_INTERVAL_MS*1000);codec_->EnableOutput(true);}
        if(!TeoAudio::Busy())codec_->OutputData(task->pcm);
        last_output_time_=std::chrono::steady_clock::now();debug_statistics_.playback_count++;
        teo_output_busy_=false;audio_queue_cv_.notify_all();
#if CONFIG_USE_SERVER_AEC
        if(task->timestamp>0){lock.lock();timestamp_queue_.push_back(task->timestamp);}
#endif
    }
}

'''+s[b:]
s=s.replace('            auto packet = std::move(audio_decode_queue_.front());','            teo_decoding_=true;auto generation=teo_generation_.load();\n            auto packet = std::move(audio_decode_queue_.front());',1)
s=s.replace('            SetDecodeSampleRate(packet->sample_rate, packet->frame_duration);','            std::unique_lock<std::mutex> decoder_lock(teo_decoder_mutex_);\n            SetDecodeSampleRate(packet->sample_rate, packet->frame_duration);',1)
s=s.replace('                audio_playback_queue_.push_back(std::move(task));','                if(generation==teo_generation_.load())audio_playback_queue_.push_back(std::move(task));\n                teo_decoding_=false;',1)
# Unlock decoder before reacquiring queue, to avoid lock inversion with ResetDecoder.
s=s.replace('                lock.lock();\n                if(generation','                decoder_lock.unlock();\n                lock.lock();\n                if(generation',1)
s=s.replace('                ESP_LOGE(TAG, "Failed to decode audio");\n                lock.lock();','                decoder_lock.unlock();\n                ESP_LOGE(TAG, "Failed to decode audio");\n                lock.lock();teo_decoding_=false;',1)
s=s.replace('bool AudioService::PushPacketToDecodeQueue(std::unique_ptr<AudioStreamPacket> packet, bool wait) {','bool AudioService::PushPacketToDecodeQueue(std::unique_ptr<AudioStreamPacket> packet, bool wait) {\n    teo_rx_packets_++;',1)
s=s.replace('        } else {\n            return false;\n        }\n    }\n    audio_decode_queue_.push_back','        } else {\n            teo_drops_++;return false;\n        }\n    }\n    audio_decode_queue_.push_back',1)
s=s.replace('    opus_decoder_->ResetState();','    teo_generation_++;\n    std::lock_guard<std::mutex> decoder_lock(teo_decoder_mutex_);\n    opus_decoder_->ResetState();\n    teo_tts_active_=false;teo_tts_ended_=false;teo_jitter_.Reset();',1)
s=s.replace('    return audio_encode_queue_.empty() && audio_decode_queue_.empty()', '    return !teo_output_busy_ && !teo_decoding_ && audio_encode_queue_.empty() && audio_decode_queue_.empty()',1)
s=s.replace('this, 4, &audio_output_task_handle_','this, 6, &audio_output_task_handle_').replace('this, 2, &opus_codec_task_handle_','this, 5, &opus_codec_task_handle_')
p.write_text(s)
# Do not drop early packets between tts.start and the scheduled Speaking transition.
edit('main/application.cc','if (device_state_ == kDeviceStateSpeaking) {\n             // Debug log','if (device_state_ == kDeviceStateSpeaking || audio_service_.TtsActive()) {\n             // Debug log')
edit('main/application.cc','            if (strcmp(state->valuestring, "start") == 0) {','            if (strcmp(state->valuestring, "start") == 0) {\n                audio_service_.BeginTts();')
old='''            } else if (strcmp(state->valuestring, "stop") == 0) {
                Schedule([this]() {
                    if (device_state_ == kDeviceStateSpeaking) {
                        if (listening_mode_ == kListeningModeManualStop) {
                            SetDeviceState(kDeviceStateIdle);
                        } else {
                            SetDeviceState(kDeviceStateListening);
                        }
                    }
                });'''
edit('main/application.cc',old,'''            } else if (strcmp(state->valuestring, "stop") == 0) {
                audio_service_.FinishTts(); // Drain tail before listening again.''')
edit('main/application.cc','            clock_ticks_++;','''            clock_ticks_++;
            if(device_state_==kDeviceStateSpeaking&&audio_service_.TtsDrained()){
                ESP_LOGI(TAG,"%s",audio_service_.TransportStatus().c_str());
                SetDeviceState(listening_mode_==kListeningModeManualStop?kDeviceStateIdle:kDeviceStateListening);
            }''')
# BeginTts resets before packets can arrive; resetting here would erase their leading words.
edit('main/application.cc','            audio_service_.ResetDecoder();\n            break;','            // Decoder already reset synchronously at tts.start.\n            break;')
# TX DMA depth 8x240 frames (~80ms at24k); leave the known-good MIC DMA unchanged.
p=vn/'main/audio/codecs/no_audio_codec.cc';s=p.read_text();a=s.index('NoAudioCodecSimplex::NoAudioCodecSimplex(');b=s.index('NoAudioCodecSimplex::NoAudioCodecSimplex(',a+1);c=s[a:b];c=c.replace('.dma_desc_num = AUDIO_CODEC_DMA_DESC_NUM,','.dma_desc_num = 8,').replace('    chan_cfg.id = (i2s_port_t)1;','    chan_cfg.dma_desc_num = AUDIO_CODEC_DMA_DESC_NUM;\n    chan_cfg.id = (i2s_port_t)1;');p.write_text(s[:a]+c+s[b:])
# Include real transport counters in the existing diagnostics tool.
p=vn/board/'teo_audio.cc';s=p.read_text().replace('  return b;\n}\nvoid StartCapture','  return std::string(b)+" "+Application::GetInstance().GetAudioService().TransportStatus();\n}\nvoid StartCapture');p.write_text(s)
print('PASS v1.1.2 Public OTA, signed boot health, TTS jitter/drain and early-packet fixes; GPIO unchanged')
