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
assert 'self.radio.' not in (main / 'mcp_server.cc').read_text()
assert 'esp32_radio.cc' not in (main / 'CMakeLists.txt').read_text()
assert 'espressif/esp_audio_codec:' not in (main / 'idf_component.yml').read_text()
assert 'esp_ota_write' not in (main / 'ota.cc').read_text()
audio = (main / 'audio/audio_service.cc').read_text()
media = audio[audio.index('void AudioService::PushMediaPcm('):audio.index('void AudioService::ClearMediaPcm(')]
assert 'teo_media_resampler_.Convert' in media and 'GetOutputSamples' not in media
assert 'AFE downstream queue full' in audio
assert 'task->media_pcm.reset' in audio and 'MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT' in audio
assert 'OutputMediaPcm(task->media_pcm.get()' in audio
assert 'TEO_MEMORY' in (board / 'teo_full.cc').read_text()
assert 'teo_epoch_' in (main / 'audio/processors/afe_audio_processor.cc').read_text()
assert 'Thiếu PSRAM cho decoder MP3' in (main / 'features/music/esp32_music.cc').read_text()
for marker in ('Ota::Activate()', 'HasActivation', 'mqtt', 'websocket'):
    assert marker.lower() in ((main / 'ota.cc').read_text() + (main / 'ota.h').read_text()).lower(), marker
with tempfile.TemporaryDirectory() as temp:
    for name in ('motor_driver', 'motor_policy', 'v116_policy', 'media_stability',
                 'full_policy', 'face_pcm', 'audio_ota', 'pcm_rate', 'avoid'):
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
