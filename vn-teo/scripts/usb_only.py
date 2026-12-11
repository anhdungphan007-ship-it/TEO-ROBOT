"""Strip network firmware installation from the generated Xiaozhi profile."""
from pathlib import Path
import re
import sys

vn = Path(sys.argv[1])
main = vn / 'main'
board = main / 'boards/bread-compact-wifi-lcd'
for path in (main / 'teo_ota_public.pem', board / 'teo_ota.cc', board / 'teo_ota.h',
             board / 'teo_ota_policy.h', board / 'teo_boot_hash.h'):
    path.unlink()

for path in (main / 'application.cc', main / 'display/lcd_display.cc',
             main / 'mcp_server.cc', main / 'audio/audio_service.cc',
             main / 'audio/codecs/no_audio_codec.cc', board / 'compact_wifi_board_lcd.cc'):
    content = path.read_text()
    content = re.sub(r'^#include "[^"\n]*teo_ota\.h"\n', '', content, flags=re.M)
    content = re.sub(r'^ *TeoOta::(?:Init|RegisterTools)\(\);\n', '', content, flags=re.M)
    content = content.replace('TeoOta::BlocksConversation() || ', '')
    content = content.replace(' && !TeoOta::BlocksConversation()', '')
    content = content.replace('TeoAudio::Busy() || TeoOta::Busy()', 'TeoAudio::Busy()')
    content = content.replace('if(!TeoOta::Busy())text', 'text')
    content = content.replace('TeoOta::Busy() ? TeoOta::Screen() : TeoMotor::Status()', 'TeoMotor::Status()')
    assert 'TeoOta::' not in content, path
    path.write_text(content)

cmake = main / 'CMakeLists.txt'
cmake.write_text(cmake.read_text().replace('                    EMBED_TXTFILES "teo_ota_public.pem"\n', ''))
ota = main / 'ota.cc'
source = ota.read_text()
start = source.index('bool Ota::Upgrade(')
end = source.index('std::vector<int> Ota::ParseVersion', start)
ota.write_text(source[:start] + '''bool Ota::StartUpgradeFromUrl(const std::string&,
                              std::function<void(int, size_t)>) {
    return false;
}

''' + source[end:])
header = main / 'ota.h'
source = header.read_text()
source = '\n'.join(line for line in source.split('\n')
                   if not any(token in line for token in ('bool StartUpgrade(', 'bool Upgrade(', 'upgrade_callback_')))
header.write_text(source)
for path in (ota, header, *board.glob('teo_*')):
    if path.suffix in ('.cc', '.h'):
        assert 'TeoOta::' not in path.read_text(), path
assert 'esp_ota_write(' not in ota.read_text()

def strip_between(path, start, end):
    source = path.read_text()
    left = source.index(start)
    right = source.index(end, left + len(start))
    path.write_text(source[:left] + source[right:])

app = main / 'application.cc'
strip_between(app, '        if (ota.HasNewVersion()) {', '        // No new version')
strip_between(app, 'bool Application::UpgradeFirmware(', 'void Application::WakeWordInvoke(')
app_header = main / 'application.h'
app_header.write_text(re.sub(r'^.*bool UpgradeFirmware\(.*\n', '', app_header.read_text(), flags=re.M))
strip_between(main / 'mcp_server.cc', '    // Firmware upgrade\n', '    // Display control\n')
strip_between(ota, 'bool Ota::StartUpgradeFromUrl(', 'std::vector<int> Ota::ParseVersion')
header.write_text(re.sub(r'^.*bool StartUpgradeFromUrl\(.*\n', '', header.read_text(), flags=re.M))

# The native LAN upload server is a second, independent network writer.
strip_between(app, '    // Start the OTA server', '    // Initialize the protocol')
app.write_text(app.read_text().replace('#include "ota_server.h"\n', ''))
cmake.write_text(cmake.read_text().replace('            "ota_server.cc"\n', ''))
for path in (main / 'ota_server.cc', main / 'ota_server.h'):
    path.unlink()
for path in main.rglob('*'):
    if path.suffix in ('.cc', '.h'):
        assert 'teo_ota.h"' not in path.read_text(), path
