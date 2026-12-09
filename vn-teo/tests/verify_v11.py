from pathlib import Path
import sys,json,subprocess
root=Path(__file__).resolve().parents[1];vn=Path(sys.argv[1])
subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror',str(root/'tests/motor_policy_test.cpp'),'-o','/tmp/teo-motor-test'],check=True)
subprocess.run(['/tmp/teo-motor-test'],check=True)
subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror','-I'+str(root/'tests/stubs'),str(root/'tests/motor_driver_test.cpp'),'-o','/tmp/teo-driver-test'],check=True)
subprocess.run(['/tmp/teo-driver-test'],check=True)
subprocess.run(['/tmp/teo-driver-test','init-fault'],check=True)
def has(path,*tokens):
 s=(vn/path).read_text()
 for token in tokens:assert ''.join(token.split()) in ''.join(s.split()),(path,token)
 return s
app=has('main/application.cc','TeoMotor::Stt(text->valuestring)','TeoMotor::Vad(speaking)','TeoMotor::Session(false)','kListeningModeAutoStop','PushPacketToDecodeQueue','PopPacketFromSendQueue','protocol_->SendAudio','audio_service_.EnableWakeWordDetection(false);','Tèo đang nghe')
assert 'EnableWakeWordDetection(true)' not in app
assert 'nvs_flash_erase()' not in (vn/'main/main.cc').read_text()
assert 'return false;' in app.split('bool Application::UpgradeFirmware',1)[1].split('auto& board',1)[0]
has('main/audio/codecs/no_audio_codec.cc','TeoMotor::Speaker();','I2S_NUM_0','(i2s_port_t)1','I2S_STD_SLOT_LEFT','I2S_STD_SLOT_BOTH')
has('main/ota_server.cc','return ESP_ERR_NOT_SUPPORTED; // No generic upload server')
has('main/mcp_server.cc','Stale motor turn rejected','if (tool_name == "self.motor.stop") { TeoMotor::Stop();')
has('main/display/lcd_display.cc','lv_timer_create','teo_motor_label_','LV_LABEL_LONG_WRAP','TÈO AI v'+(root/'profile/VERSION').read_text().strip())
has('main/boards/bread-compact-wifi-lcd/teo_motor.cc','esp_timer_start_periodic(timer,10000)','WIFI_EVENT_STA_DISCONNECTED','IP_EVENT_STA_LOST_IP','LEDC_TIMER_10_BIT','ledc_set_duty','ledc_update_duty','ledc_stop')
has('main/boards/bread-compact-wifi-lcd/config.h','#define LCD_TYPE_ST7789_SERIAL','#define DISPLAY_WIDTH 128','#define DISPLAY_HEIGHT 160')
(root/'test-results.json').write_text(json.dumps({'passed':True,'host_policy':True,'actual_driver_host_hal':True,'pinned_native_hooks':True,'hardware_tested':False,'acoustic_stop_during_playback_tested':False},indent=2))
print('PASS native integration contract; hardware and acoustic verification remain manual')
