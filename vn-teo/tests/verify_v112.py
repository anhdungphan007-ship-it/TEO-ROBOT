from pathlib import Path
import subprocess,sys,json
r=Path(__file__).resolve().parents[1];vn=Path(sys.argv[1])
subprocess.run([sys.executable,str(r/'tests/verify_v111.py'),str(vn)],check=True)
subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror',str(r/'tests/public_ota_test.cpp'),'-o','/tmp/teo-public-test'],check=True)
subprocess.run(['/tmp/teo-public-test'],check=True)
a=(vn/'main/audio/audio_service.cc').read_text();h=(vn/'main/audio/audio_service.h').read_text();app=(vn/'main/application.cc').read_text();o=(vn/'main/boards/bread-compact-wifi-lcd/teo_ota.cc').read_text()
for t in ['BeginTts','TtsDrained','decoder_lock.unlock();','teo_generation_','teo_decoding_=false','teo_jitter_.Ready','teo_drops_++']:assert t in a,t
assert '#define MAX_PLAYBACK_TASKS_IN_QUEUE 12' in h
assert 'ota.MarkCurrentVersionValid();' not in app
assert 'audio_service_.FinishTts();' in app and 'audio_service_.TtsActive()' in app
assert 'releases/latest' in o and 'teo_public::ReleaseAllowed' in o and 'TEO_OTA_RELAY_URL' not in o
assert 'esp_reset_reason()==ESP_RST_BROWNOUT' in o
results=json.loads((r/'test-results.json').read_text());results.update(public_ota_host_tests=True,stable_only=True,jitter_policy_tested=True,early_packet_and_tail_hooks=True,rollback_early_validation_removed=True,rollback_hardware_tested=False,ota_hardware_tested=False,audio_hardware_tested=False)
(r/'test-results.json').write_text(json.dumps(results,indent=2));print('PASS v1.1.2 software contracts; hardware OTA/rollback/acoustics UNVERIFIED')
