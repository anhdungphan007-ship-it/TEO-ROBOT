"""Host regressions and USB-only generated source checks."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
vn = Path(sys.argv[1])
main = vn / 'main'
board = main / 'boards/bread-compact-wifi-lcd'
assert not (board / 'teo_ota.cc').exists()
assert not (main / 'teo_ota_public.pem').exists()
assert not (main / 'ota_server.cc').exists()
assert 'ota_server' not in (main / 'application.cc').read_text()
assert 'ota_server.cc' not in (main / 'CMakeLists.txt').read_text()
assert 'self.upgrade_firmware' not in (main / 'mcp_server.cc').read_text()
assert 'esp_ota_write' not in (main / 'ota.cc').read_text()
assert 'self.radio.' not in (main / 'mcp_server.cc').read_text()
assert 'TeoStream::Hls(' in (main / 'features/music/esp32_music.cc').read_text()
assert 'TeoStream::Hls(' in (main / 'features/music/esp32_radio.cc').read_text()
assert 'self.media.play_hls' in (board / 'teo_full.cc').read_text()
audio = (main / 'audio/audio_service.cc').read_text()
media = audio[audio.index('void AudioService::PushMediaPcm('):audio.index('void AudioService::ClearMediaPcm(')]
assert 'teo_media_resampler_.Convert' in media and 'GetOutputSamples' not in media
assert 'AFE downstream queue full' in audio
full = (board / 'teo_full.cc').read_text()
assert 'strcmp(line, "HELP")' in full
assert 'strcmp(line, "TEO_MOTOR_STATUS")' in full
assert 'sscanf(line, "TEO_MOTOR_TEST' in full
assert 'strcmp(line, "TEO_MOTOR_STOP")' in full
for marker in ('Ota::Activate()', 'HasActivation', 'mqtt', 'websocket'):
    assert marker.lower() in ((main / 'ota.cc').read_text() + (main / 'ota.h').read_text()).lower(), marker
with tempfile.TemporaryDirectory() as temp:
    for name in ('motor_driver', 'motor_policy', 'v116_policy', 'media_stability',
                 'full_policy', 'face_pcm', 'audio_ota', 'pcm_rate'):
        candidate = root / 'tests' / (name + '_test.cpp')
        binary = Path(temp) / name
        subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror',
                        '-I' + str(root / 'tests/stubs'), str(candidate), '-o', str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
        if name == 'motor_driver':
            subprocess.run([str(binary), 'fault'], check=True)
(root / 'test-results.json').write_text(json.dumps({
    'passed': True, 'usb_only_source': True, 'motor_hal': True,
    'media_policies': True, 'hardware_tested': False
}))
