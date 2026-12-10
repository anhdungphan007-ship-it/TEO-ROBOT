"""Focused v116 fixes. Reuse native Helix/ESP AAC decoders; no second audio driver."""
from pathlib import Path
import sys
vn=Path(sys.argv[1]);board=vn/'main/boards/bread-compact-wifi-lcd'
def edit(path,old,new):
 p=vn/path;s=p.read_text();assert old in s,(path,old[:100]);p.write_text(s.replace(old,new))
# The v115 face does not use the old FFT canvas. Its unbounded memcpy and forced task
# deletion must not run alongside the face or the PCM worker.
p=vn/'main/display/lcd_display.cc';s=p.read_text()
def replace_method(name,body):
 global s
 a=s.index(name);start=s.index('{',a);depth=1;b=start+1
 while depth:
  depth+=(s[b]=='{')-(s[b]=='}');b+=1
 s=s[:start+1]+body+s[b-1:]
replace_method('void LcdDisplay::StartFFT()', '\n    // TEO uses the PCM face, not a competing FFT/LVGL task.\n')
replace_method('void LcdDisplay::StopFFT()', '\n    // No FFT task exists in this profile.\n')
replace_method('int16_t* LcdDisplay::MakeAudioBuffFFT(size_t sample_count)', '\n    (void)sample_count;return nullptr;\n')
replace_method('void LcdDisplay::FeedAudioDataFFT(int16_t* data, size_t sample_count)', '\n    (void)data;(void)sample_count;\n')
replace_method('void LcdDisplay::ReleaseAudioBuffFFT(int16_t* buffer)', '\n    (void)buffer;\n')
p.write_text(s)
# Native MP3 player remains Helix. Stream ID3 stripping handles tags fragmented across
# HTTP chunks instead of treating artwork bytes as audio and repeatedly losing sync.
p=vn/'main/features/music/esp32_music.cc';s=p.read_text();s='#include "boards/bread-compact-wifi-lcd/teo_stream_policy.h"\n'+s
s=s.replace('    auto active = [this]() {', '    auto active = [this]() {')
a=s.index('    auto active = [this]() {',s.index('void Esp32Music::DownloadAudioStream'))
s=s[:a]+'    teo_stream::Id3Aac id3;\n    auto payload=[&](const uint8_t* p,size_t n){return id3.Feed(p,n,sink);};\n'+s[a:]
s=s.replace('TeoStream::Bytes(music_url, sink, active);','TeoStream::Bytes(music_url, payload, active);')
# The old player cleared old data as soon as network EOF arrived, dropping remaining
# MP3 frames held in the decoder input buffer. Continue draining that buffer at EOF.
s=s.replace('                        break;\n                    }\n                    // Wait for new data', '                        if(bytes_left>=128)goto teo_decode_tail;\n                        break;\n                    }\n                    // Wait for new data',1)
s=s.replace('        // Attempt to find MP3 frame sync','        teo_decode_tail:\n        // Attempt to find MP3 frame sync')
# Guard left-over capacity rather than silently discarding bytes.
s=s.replace('                size_t space_available = INPUT_BUF - bytes_left;', '                if(bytes_left<0||size_t(bytes_left)>INPUT_BUF||chunk.size>INPUT_BUF-size_t(bytes_left)){heap_caps_free(chunk.data);throw std::runtime_error("MP3 input vượt giới hạn");}\n                size_t space_available = INPUT_BUF - bytes_left;')
# Drop historical fixed sleeps: the lightweight face updates itself from actual PCM.
s=s.replace('                vTaskDelay(pdMS_TO_TICKS(150));','')
p.write_text(s)
# VAD refresh is from the real processor state while feeding real microphone blocks.
# It cannot regrant a consumed turn and actual DAC output still imposes echo cooldown.
edit('main/audio/audio_service.h','    bool voice_detected_ = false;','    std::atomic<bool> voice_detected_{false};')
edit('main/audio/audio_service.cc','                    audio_processor_->Feed(std::move(data));','                    audio_processor_->Feed(std::move(data));\n                    TeoMotor::Vad(voice_detected_.load());')
p=vn/'main/audio/audio_service.cc';s=p.read_text();s='#include "boards/bread-compact-wifi-lcd/teo_motor.h"\n'+s
# Bounded producer waits allow shutdown/reconnect to unwind instead of holding a
# network/input task forever when the consumer is gone.
s=s.replace('audio_queue_cv_.wait(lock, [this]() { return audio_encode_queue_.size() < MAX_ENCODE_TASKS_IN_QUEUE; });','''if(!audio_queue_cv_.wait_for(lock,std::chrono::milliseconds(250),[this](){return service_stopped_||audio_encode_queue_.size()<MAX_ENCODE_TASKS_IN_QUEUE;})||service_stopped_) {ESP_LOGW(TAG,"MIC encode queue stalled250ms; drop frame, retain service");return;}''')
s=s.replace('audio_queue_cv_.wait(lock, [this]() { return audio_decode_queue_.size() < MAX_DECODE_PACKETS_IN_QUEUE; });','''if(!audio_queue_cv_.wait_for(lock,std::chrono::milliseconds(250),[this](){return service_stopped_||audio_decode_queue_.size()<MAX_DECODE_PACKETS_IN_QUEUE;})||service_stopped_){teo_drops_++;return false;}''')
# Decoded PCM, including short Opus frames, can reach a 360ms target only if queue
# duration capacity permits it. Cap priming at half the bounded frame capacity;
# retain original360ms maximum and500ms starvation timeout.
s=s.replace('if(!teo_jitter_.Ready(ms,teo_tts_ended_,esp_timer_get_time()/1000)){','if(!teo_jitter_.Ready(ms,teo_tts_ended_,esp_timer_get_time()/1000,std::min(360, std::max(20, int(task_frame_ms_*MAX_PLAYBACK_TASKS_IN_QUEUE/2))))){') if False else s
# Keep v113 jitter defaults until real packet timing demonstrates a better target.
p.write_text(s)
# New regression instrumentation: heap and stack outside the high-priority PCM path.
p=vn/'main/application.cc';s=p.read_text();needle='            clock_ticks_++;';assert needle in s
s=s.replace(needle,needle+'''\n            static int64_t teo_diag_at=0;if(esp_timer_get_time()-teo_diag_at>=30000000&&(teo_diag_at=esp_timer_get_time())){ESP_LOGI(TAG,"TEO %s state=%d heap=%u largest=%u psram=%u stack=%u; %s",esp_app_get_description()->version,int(device_state_),unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),unsigned(uxTaskGetStackHighWaterMark(nullptr)),audio_service_.TransportStatus().c_str());}''')
p.write_text(s)
print('PASS v116 native patch: no FFT task/unsafe copy, MP3 routing and ID3/tail fixes, bounded audio producer waits, real VAD refresh, diagnostics')


# Malformed server metadata is ignored rather than dereferencing null JSON strings.
edit('main/application.cc','        auto type = cJSON_GetObjectItem(root, "type");','        auto type = cJSON_GetObjectItem(root, "type");\n        if(!cJSON_IsString(type))return;')
edit('main/application.cc','            auto state = cJSON_GetObjectItem(root, "state");','            auto state = cJSON_GetObjectItem(root, "state");\n            if(!cJSON_IsString(state))return;')

# Prevent all new listening sessions while manual TeoOTA is pending.
app_path = vn / 'main/application.cc'
app_source = app_path.read_text()
old = '!TeoAudio::Busy() && !TeoOta::Busy() && !TeoFull::Halted()'
assert old in app_source
app_source = app_source.replace(old, '!TeoAudio::Busy() && !TeoOta::BlocksConversation() && !TeoFull::Halted()')
for method in ('StartListening', 'ToggleChatState', 'WakeWordInvoke', 'OnWakeWordDetected', 'SetListeningMode'):
    prefix = f'void Application::{method}('
    if prefix in app_source:
        start = app_source.index('{', app_source.index(prefix)) + 1
        app_source = app_source[:start] + '\n    if (TeoOta::BlocksConversation()) return;' + app_source[start:]
old = 'Schedule([this]() {\n            if (!protocol_->IsAudioChannelOpened()) {'
assert old in app_source
app_source = app_source.replace(old, 'Schedule([this]() {\n            if (TeoOta::BlocksConversation()) return;\n            if (!protocol_->IsAudioChannelOpened()) {')
notification = 'Schedule([this, notification_text, notification_use_llm]() {'
assert notification in app_source
app_source = app_source.replace(notification, notification + '\n                    if (TeoOta::BlocksConversation()) return;')
app_source = '#include "esp_app_desc.h"\n' + app_source
app_source = app_source.replace('!TeoOta::BlocksConversation() &&', '!TeoOta::BlocksConversation() && !TeoFull::BlocksConversation() &&')
app_source = app_source.replace('if (TeoOta::BlocksConversation()) return;', 'if (TeoOta::BlocksConversation() || TeoFull::BlocksConversation()) return;')
app_path.write_text(app_source)

# Tool callbacks run on the app loop; waiting for PCM here would deadlock pause.
# The queued response is explicit and status reports real PCM or the error.
mcp_path = vn / 'main/mcp_server.cc'
mcp_source = mcp_path.read_text()
for tool in ('self.music.play_song', 'self.radio.play_station', 'self.radio.play_url'):
    start = mcp_source.index(f'AddTool("{tool}",')
    end = mcp_source.index('});', mcp_source.index('-> ReturnValue', start)) + 3
    tool_source = mcp_source[start:end]
    assert 'return TeoFull::Status();' in tool_source
    tool_source = tool_source.replace(
        'return TeoFull::Status();',
        'return std::string("Đã nhận yêu cầu, chưa phát. Chỉ báo đang phát nếu self.teo.status xác nhận PCM; nếu lỗi hãy báo lỗi.");')
    tool_source = tool_source.replace('Phát bài hát online ngay lập tức.', 'Gửi yêu cầu, chờ PCM.')
    tool_source = tool_source.replace('Starts playing the radio station immediately.', 'Queues playback. Check self.teo.status before claiming PCM.')
    tool_source = tool_source.replace('Starts playing the radio stream immediately.', 'Queues playback. Check self.teo.status before claiming PCM.')
    mcp_source = mcp_source[:start] + tool_source + mcp_source[end:]
mcp_path.write_text(mcp_source)
