from pathlib import Path
import shutil,sys
root=Path(__file__).resolve().parents[1];vn=Path(sys.argv[1]).resolve();board='main/boards/bread-compact-wifi-lcd'
def edit(path,old,new,count=1):
 p=vn/path;s=p.read_text();assert s.count(old)==count,(path,old,s.count(old));p.write_text(s.replace(old,new))
for name in ['teo_audio.h','teo_audio.cc','teo_audio_policy.h','teo_ota.h','teo_ota.cc','teo_ota_policy.h','teo_boot_hash.h']:
 shutil.copy(root/'profile'/name,vn/board/name)
shutil.copy(root/'profile/teo_ota_public.pem',vn/'main/teo_ota_public.pem')
edit('main/CMakeLists.txt','                    EMBED_FILES ${LANG_SOUNDS}', '                    EMBED_TXTFILES "teo_ota_public.pem"\n                    EMBED_FILES ${LANG_SOUNDS}')
edit('CMakeLists.txt','set(PROJECT_VER "1.1.0")','set(PROJECT_VER "1.1.1")')
edit(board+'/compact_wifi_board_lcd.cc','#include "teo_motor.h"','#include "teo_motor.h"\n#include "teo_audio.h"\n#include "teo_ota.h"')
edit(board+'/compact_wifi_board_lcd.cc','        TeoMotor::RegisterTools();','        TeoMotor::RegisterTools();\n        TeoAudio::Init();\n        TeoAudio::RegisterTools();\n        TeoOta::RegisterTools();')
for path in ['main/application.cc','main/audio/audio_service.cc','main/audio/codecs/no_audio_codec.cc','main/display/lcd_display.cc']:
 p=vn/path;p.write_text('#include "boards/bread-compact-wifi-lcd/teo_audio.h"\n#include "boards/bread-compact-wifi-lcd/teo_ota.h"\n'+p.read_text())
# Replace only the existing codec I/O functions; keep native audio service, Opus and protocol.
p=vn/'main/audio/codecs/no_audio_codec.cc';s=p.read_text();a=s.index('int NoAudioCodec::Write(');b=s.index('// Delegating constructor:',a)
s=s[:a]+'''int NoAudioCodec::Write(const int16_t* data, int samples) {
    TeoMotor::Speaker();
    std::lock_guard<std::mutex> lock(data_if_mutex_);
    static std::array<int32_t,512> buffer;int done=0;const int volume=output_volume_;
    while(done<samples){int count=std::min(256,samples-done);for(int i=0;i<count;i++)buffer[2*i]=buffer[2*i+1]=teo_audio::Dac(data[done+i],volume);
        size_t bytes=0;auto err=i2s_channel_write(tx_handle_,buffer.data(),count*2*sizeof(int32_t),&bytes,500);
        TeoAudio::Output(bytes,err!=ESP_OK||bytes!=count*2*sizeof(int32_t));
        done+=bytes/(2*sizeof(int32_t));if(err!=ESP_OK||bytes!=count*2*sizeof(int32_t)){ESP_LOGE(TAG,"TX short write/error");break;}
    }
    return done;
}

int NoAudioCodec::Read(int16_t* dest, int samples) {
    static std::array<int32_t,512> buffer;int done=0;
    while(done<samples){int count=std::min(512,samples-done);size_t bytes=0;auto err=i2s_channel_read(rx_handle_,buffer.data(),count*sizeof(int32_t),&bytes,500);
        if(err!=ESP_OK||bytes%sizeof(int32_t)||!bytes){TeoAudio::RxError();break;}
        int n=bytes/sizeof(int32_t);TeoAudio::Input(dest+done,buffer.data(),n);done+=n;
    }
    return done;
}

'''+s[b:];s='#include <array>\n#include "boards/bread-compact-wifi-lcd/teo_audio_policy.h"\n'+s;p.write_text(s)
edit('main/audio/audio_codec.cc','    if (samples > 0) {','    if (samples > 0 && static_cast<size_t>(samples) == data.size()) {')
# Honor persisted zero volume rather than silently unmuting at boot.
edit('main/audio/audio_codec.cc','    if (output_volume_ <= 0) {','    if (output_volume_ < 0 || output_volume_ > 100) {')
# Test capture uses the one existing RX task; never race a second I2S reader.
edit('main/audio/audio_service.cc','void AudioService::AudioInputTask() {\n    while (true) {','''void AudioService::AudioInputTask() {
    while (true) {
        if (TeoAudio::Capturing()) { std::vector<int16_t> data; ReadAudioData(data,16000,160); continue; }''')
edit('main/audio/audio_service.cc','            pdFALSE, pdFALSE, portMAX_DELAY);','            pdFALSE, pdFALSE, pdMS_TO_TICKS(50));')
edit('main/audio/audio_service.cc','        if (audio_input_need_warmup_) {','        if (!bits) continue;\n        if (audio_input_need_warmup_) {')
edit('main/audio/audio_service.cc','        codec_->OutputData(task->pcm);','        if (!TeoAudio::Busy()) codec_->OutputData(task->pcm);')
# Native AFE: no blind AGC increase. Small VAD hangover change only; keep continuous frames.
edit('main/audio/processors/afe_audio_processor.cc','#include "afe_audio_processor.h"','#include "afe_audio_processor.h"\n#include "settings.h"')
edit('main/audio/processors/afe_audio_processor.cc','afe_config->vad_mode = VAD_MODE_0;','afe_config->vad_mode = VAD_MODE_1;')
edit('main/audio/processors/afe_audio_processor.cc','afe_config->vad_min_noise_ms = 100;','afe_config->vad_min_noise_ms = 240;\n    afe_config->vad_delay_ms = 128;\n    afe_config->vad_min_speech_ms = 64;')
edit('main/audio/processors/afe_audio_processor.cc','afe_config->agc_init = false;','Settings teo_settings("teo_audio_v111",false);\n    afe_config->agc_init = teo_settings.GetInt("agc",0) != 0; // opt-in; default OFF')
# Make the app idle and stop native AI transport before maintenance. Motor latch is separate.
edit('main/application.h','    void StopListening();','    void StopListening();\n    void PauseForMaintenance();')
edit('main/application.cc','void Application::Reboot() {','''void Application::PauseForMaintenance() {
    TeoMotor::Session(false);
    audio_service_.EnableVoiceProcessing(false);
    audio_service_.EnableWakeWordDetection(false);
    audio_service_.ResetDecoder();
    if(protocol_ && protocol_->IsAudioChannelOpened()) protocol_->CloseAudioChannel();
    SetDeviceState(kDeviceStateIdle);
}

void Application::Reboot() {''')
edit('main/application.cc','    teo_ready_ = true; // OpenAudioChannel retries native transport after initial Start failure.','    teo_ready_ = true; // OpenAudioChannel retries native transport after initial Start failure.\n    TeoOta::Init();')
edit('main/application.cc','            // Retry only from idle; native WifiStation owns Wi-Fi reconnection.','''            if ((TeoAudio::Busy() || TeoOta::Busy()) &&
                (device_state_ == kDeviceStateListening || device_state_ == kDeviceStateSpeaking)) PauseForMaintenance();
            // Retry only from idle; native WifiStation owns Wi-Fi reconnection.''')
edit('main/application.cc','if (teo_ready_ && protocol_ && device_state_ == kDeviceStateIdle && teo_now >= teo_retry_at_)','if (teo_ready_ && protocol_ && !TeoAudio::Busy() && !TeoOta::Busy() && device_state_ == kDeviceStateIdle && teo_now >= teo_retry_at_)')
# Footer already has a lightweight LVGL timer. Use it for real OTA progress, not another UI task.
edit('main/display/lcd_display.cc','auto text = TeoMotor::Status();','auto text = TeoOta::Busy() ? TeoOta::Screen() : TeoMotor::Status();')
for path in ['main/application.cc','main/display/lcd_display.cc']:
 p=vn/path;p.write_text(p.read_text().replace('TÈO AI v1.1.0','TÈO AI v1.1.1'))
print('PASS v1.1.1 native audio/maintenance/signed OTA hooks; GPIO unchanged')
