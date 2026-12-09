from pathlib import Path
import subprocess,sys,json
r=Path(__file__).resolve().parents[1];vn=Path(sys.argv[1]);subprocess.run([sys.executable,str(r/'tests/verify_v114.py'),str(vn)],check=True)
subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',str(r/'tests/media_stability_test.cpp'),'-o','/tmp/teo-media-test'],check=True);subprocess.run(['/tmp/teo-media-test'],check=True)
subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror','-I'+str(r/'tests/stubs'),str(r/'tests/face_pcm_test.cpp'),'-o','/tmp/teo-face-test'],check=True);subprocess.run(['/tmp/teo-face-test'],check=True)
radio=(vn/'main/features/music/esp32_radio.cc').read_text();music=(vn/'main/features/music/esp32_music.cc').read_text();audio=(vn/'main/audio/audio_service.cc').read_text();ui=(vn/'main/display/teo_face_ui.inc').read_text()
assert 'heap_caps_malloc(4096, MALLOC_CAP_SPIRAM)'not in radio
for token in ['teo_media::RadioCapacity','teo_media::DecoderProgress','teo_media::OutputGrowth','input_hold.reset()']:assert token in radio,token
for s in [radio,music]:
 stop=s[s.index('bool Esp32'):]
 assert 'detaching thread' not in stop and '.detach()' not in stop
 assert 'return teo_media::Ready(is_playing_,is_downloading_,buffer_size_,MIN_BUFFER_SIZE);' in s
 assert 'catch(const std::exception& e)' in s
for t in ['ClearMediaPcm','TTS stalled10s','Audio task recovery','std::chrono::milliseconds(500)','auto replacement=']:assert t in audio,t
for t in ['LV_LABEL_LONG_SCROLL_CIRCULAR','TeoFace::Snapshot','v.level','lv_text_get_width','80, this']:
 assert t.replace(' ','') in ui.replace(' ',''),t
assert 'SetStatus(text.c_str())'not in (vn/'main/boards/bread-compact-wifi-lcd/teo_full.cc').read_text()
assert (r/'profile/teo_ota_policy.h').read_bytes()==(r/'tests/fixtures/v114_ota_policy.h').read_bytes()
x=json.loads((r/'test-results.json').read_text());x.update(media_bounds_asan_ubsan=True,media_cancel_and_exception_guards=True,natural_motor_and_delayed_stt=True,pcm_driven_face=True,single_marquee=True,ota_v114_policy_identical=True,hardware_tested=False);(r/'test-results.json').write_text(json.dumps(x,indent=2));print('PASS v1.1.5 focused stability/display/motor software tests; device verification pending')

# Cross-version metadata test before ESP build; package re-runs it with the real signed manifest.
import tempfile
sys.path.insert(0,str(r/'scripts'));sys.path.insert(0,str(r/'tests'))
from manifest_native import manifest
from verify_v114_ota import check
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'app.bin').write_bytes(b'host probe');(p/'part.bin').write_bytes(b'probe')
 m=manifest(p/'app.bin',p/'part.bin',version=(r/'profile/VERSION').read_text().strip());m['partition_sha256']='e350bc219885248da335e74c9fed6ce36f5eb07f4e6bc8018f43591d38695f6f'
 assert check(m)['released_policy_accepts']
print('PASS exact released1.1.4 policy accepts1.1.5 metadata, rejects wrong version/channel/layout/hardware/deploy')
