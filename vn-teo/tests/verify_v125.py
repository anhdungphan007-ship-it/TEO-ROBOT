"""Motorfix.1 regression + real sensor policy, no hardware success claims."""
from pathlib import Path
import hashlib,json,subprocess,sys,tempfile,re
r=Path(__file__).resolve().parents[1];vn=Path(sys.argv[1]);m=vn/'main';b=m/'boards/bread-compact-wifi-lcd'
def compact(s):return ''.join(s.split())
with tempfile.TemporaryDirectory()as tmp:
 for name in ('motor_driver','motor_policy','face_pcm','audio_ota','smart_sensor','auto_policy','auto_driver','web_policy'):
  out=Path(tmp)/name
  subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror','-I'+str(r/'tests/stubs'),str(r/'tests'/f'{name}_test.cpp'),'-o',str(out)],check=True)
  subprocess.run([str(out)],check=True)
  if name=='motor_driver':subprocess.run([str(out),'fault'],check=True)

web=(b/'teo_web.cc').read_text();assert 'X-TEO-PIN' in web and 'HTTP_POST' in web and 'config.server_port=8080' in web
html=(b/'teo_web_ui.h').read_text();js=html.split('<script>',1)[1].split('</script>',1)[0]
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'web.js';p.write_text(js);subprocess.run(['node','--check',str(p)],check=True)
config=(b/'config.h').read_text();lcd=(m/'display/lcd_display.cc').read_text();ui=(m/'display/teo_face_ui.inc').read_text();audio=(m/'audio/audio_service.cc').read_text();app=(m/'application.cc').read_text();mcp=(m/'mcp_server.cc').read_text();full=(b/'teo_full.cc').read_text();cmake=(m/'CMakeLists.txt').read_text()
for token in ('TEO_AUTO_START','TEO_AUTO_STOP','TEO_AUTO_STATUS','TEO_SENSOR_STATUS','TEO_SCAN_STATUS','TEO_MOTOR_STATUS','TEO_RAM_STATUS','self.auto.start','self.auto.stop','self.auto.status','teo_auto::Navigator','TeoMotor::AutoDrive'):
 assert token in full,token
assert 'self.auto.stop' in mcp
assert '#include "teo_auto_policy.h"' in (b/'teo_motor.cc').read_text()
for token in ('#define DISPLAY_WIDTH 160','#define DISPLAY_HEIGHT 128','#define DISPLAY_SWAP_XY true','#define DISPLAY_OFFSET_X 0','#define DISPLAY_OFFSET_Y 0'):assert token in config,token
for bad in ('"features/music/','"display/touch_gesture_controller.cc"','gif/lvgl_gif.cc'):assert bad not in cmake,bad
for bad in ('Esp32Music','Esp32Radio','Esp32SdMusic','self.media.','self.music.','self.radio.','self.sdmusic.','self.screen.set_rotation'):assert bad not in app+mcp+audio,bad
for bad in ('teo_media_control','Control(void','FindMusic','SoundCloud','archive.org','radio.play','new std::thread'):
 assert bad not in full,bad
assert not (m/'features/music').exists()
assert not (b/'teo_stream.cc').exists()
assert 'PushMediaPcm'not in audio and 'task->media'not in audio
assert '.sw_rotate=true'not in compact(lcd)
for bad in ('fft_real','fft_imag','hanning_window_float','gif_controller_','SetRotation(rotation_degree,false)'):assert bad not in compact(lcd),bad
assert re.search(r'^#define TAG\s+"LcdDisplay"',lcd,re.M)
for color in set(re.findall(r'\bDARK_[A-Z_]+_COLOR\b',lcd)):
 assert re.search(r'^#define\s+'+color+r'\s+',lcd,re.M),color
for token in ('TeoFace::Pcm','i2s_channel_write','i2s_channel_read'):assert token in(m/'audio/codecs/no_audio_codec.cc').read_text()
for token in ('OpusCodecTask','AudioInputTask','AudioOutputTask','AFE downstream queue full','FinishTts','TtsDrained'):
 assert token in audio+(m/'audio/audio_service.h').read_text(),token
from source_contract import body,digest
for key,sha in json.loads((r/'tests/fixtures/motorfix1-audio-contract.json').read_text()).items():
 file,signature=key.split('|',1)
 if file.startswith('audio/processors/afe_audio_processor.'):continue # exact original digest checked by afe_lifecycle.patch before editing
 data=(m/file).read_text();actual=hashlib.sha256((m/file).read_bytes()).hexdigest()if signature=='whole'else digest(body(data,signature));assert actual==sha,key
assert app.index('TeoFull::Init()')<app.index('board.StartNetwork()')
notice=body(app,'void Application::TeoNoticeTick()')
for forbidden in ('SendTextNotice','SendWakeWordDetected','BeginMaintenance','EndMaintenance','StartListening','OpenAudioChannel','SendText'):
 assert forbidden not in notice,forbidden
assert 'SendTextNotice' not in app+(m/'protocols/protocol.cc').read_text()+(m/'protocols/protocol.h').read_text()
assert 'done = true' in notice and 'OGG_POPUP' in notice and 'kDeviceStateIdle' in notice
assert 'TeoMotor::ReadyForCommand' in notice and 'TeoFull::MotionAllowed' in notice
afe=(m/'audio/processors/afe_audio_processor.cc').read_text()
for signature in ('void AfeAudioProcessor::Feed(', 'void AfeAudioProcessor::Start()', 'void AfeAudioProcessor::Stop()'):
 assert 'lifecycle_mu_' in body(afe,signature)
assert '!IsRunning()' in body(afe,'void AfeAudioProcessor::Feed(')
assert 'generation != generation_' in afe and 'pdMS_TO_TICKS(30)' in afe
assert 'output_buffer_.clear()' in body(afe,'void AfeAudioProcessor::Stop()')
assert 'reset_buffer' in body(afe,'void AfeAudioProcessor::Stop()')
from afe_lifecycle_test import run
run(m/'audio/processors/afe_audio_processor.cc')
assert 'esp_ota_write'not in(m/'ota.cc').read_text() and not(m/'ota_server.cc').exists()
assert 'models_list_'in(m/'assets.cc').read_text() and 'cJSON_GetObjectItem(root, "emoji_collection")'not in(m/'assets.cc').read_text()
assert 'ResetEmergency'not in full[full.index('if(released)'):full.index('if(released)')+200].replace(' ','') if 'if(released)'in full else True
assert '.bin'not in config
assert 'lv_timer_create' in ui and 'PupilShift' in ui and 'LV_LABEL_LONG_SCROLL_CIRCULAR' in ui
assert 'gpio_intr_disable(GPIO_NUM_40)'in full # only explicit disable, not startup
assert (r/'profile/partitions.csv').read_bytes()==(r/'tests/fixtures/motorfix1-partitions.csv').read_bytes()
(r/'test-results.json').write_text(json.dumps(dict(passed=True,baseline='7862a440b55951b8343af947de3edf6d0620bcf3',motor_policy_regression=True,motor_hal=True,sensor_state_machine=True,autonomous_state_machine=True,autonomous_pwm_offline=True,local_one_shot_notice=True,afe_lifecycle_source_checks=True,fixed_landscape_bounds=True,media_removed_source=True,audio_pipeline_contract_except_afe_lifecycle=True,web_auth_policy=True,web_lease_hal=True,web_js_syntax=True,hardware_tested=False),indent=2))
print('PASS v2.0.2 software checks; physical display/servo/echo/braking/local boot cue/acoustics/RAM soak NOT tested')
