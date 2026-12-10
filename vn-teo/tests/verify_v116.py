from pathlib import Path
import subprocess,sys,json
r=Path(__file__).resolve().parents[1];vn=Path(sys.argv[1])
subprocess.run([sys.executable,str(r/'tests/verify_v115.py'),str(vn)],check=True)
subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',str(r/'tests/v116_policy_test.cpp'),'-o','/tmp/teo116-test'],check=True)
subprocess.run(['/tmp/teo116-test'],check=True)
subprocess.run([sys.executable,str(r/'tests/nvs_ota_fault_test.py')],check=True)
lcd=(vn/'main/display/lcd_display.cc').read_text();audio=(vn/'main/audio/audio_service.cc').read_text();full=(vn/'main/boards/bread-compact-wifi-lcd/teo_full.cc').read_text();ota=(r/'profile/teo_ota.cc').read_text()
start=lcd.index('void LcdDisplay::StartFFT()');end=lcd.index('void LcdDisplay::StopFFT()',start)
assert 'xTaskCreate'not in lcd[start:end]
start=lcd.index('void LcdDisplay::FeedAudioDataFFT');end=lcd.index('void LcdDisplay::ReleaseAudioBuffFFT',start)
assert 'memcpy'not in lcd[start:end]
assert 'app.GetMusic()->StartStreaming(v)' in full and 'self.media.play_mp3' in full
assert 'pending_version' in ota and 'self.ota.ups_confirm' in ota
assert 'TeoMotor::Vad(voice_detected_.load())'in audio
assert 'MIC encode queue stalled250ms' in audio
assert 'TeoStream::Bytes(music_url, payload, active)'in(vn/'main/features/music/esp32_music.cc').read_text()
# Byte-identical released v115 acceptance code, tested on new metadata before costly build.
import tempfile
sys.path[:0]=[str(r/'scripts'),str(r/'tests')]
from manifest_native import manifest
from verify_v114_ota import check
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'a').write_bytes(b'probe');(p/'p').write_bytes(b'probe')
 m=manifest(p/'a',p/'p');m['partition_sha256']='e350bc219885248da335e74c9fed6ce36f5eb07f4e6bc8018f43591d38695f6f';assert check(m,current='1.1.7')['released_policy_accepts']
x=json.loads((r/'test-results.json').read_text());x.update(version=(r/'profile/VERSION').read_text().strip(),v115_ota_policy_identical=True,continuous_vad_replay_test=True,legacy_fft_removed=True,mp3_routing_id3_tail=True,bounded_audio_producers=True,hardware_tested=False)
(r/'test-results.json').write_text(json.dumps(x,indent=2));print('PASS v116 host/HAL regression and OTA layout/policy; device acoustics/latency/OTA still untested')
