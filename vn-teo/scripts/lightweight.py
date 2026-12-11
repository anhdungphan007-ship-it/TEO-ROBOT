"""Remove legacy radio from the generated fixed TEO board."""
from pathlib import Path
import re
import shutil
import sys

main = Path(sys.argv[1]) / 'main'
board = main / 'boards/bread-compact-wifi-lcd'
profile = Path(__file__).resolve().parents[1] / 'profile'
shutil.copyfile(profile / 'teo_avoid.h', board / 'teo_avoid.h')

def edit(name, pattern, replacement=''):
    p = main / name
    s, count = re.subn(pattern, replacement, p.read_text(), flags=re.M)
    assert count, (p, pattern)
    p.write_text(s)

edit('CMakeLists.txt', r'^ *"features/music/esp32_(radio|sd_music)\.cc"\n')
edit('idf_component.yml', r'^ *espressif/esp_audio_codec:.*\n')
edit('application.h', r'^.*(?:#include "esp32_radio.h"|Esp32Radio\*).*$\n')
edit('application.cc', r'^    radio_ = new Esp32Radio\(\);\n    if \(radio_ != nullptr\) \{\n        radio_->Initialize\(\);\n    \}\n')
edit('application.cc', r'^.*radio_ && radio_->IsPlaying\(\).*\n')
edit('mcp_server.cc', r'^#include "esp32_radio.h"\n')
edit('mcp_server.cc', r'^    auto radio = Application::GetInstance\(\).GetRadio\(\);[\s\S]*?(?=^#ifdef CONFIG_SD_CARD_ENABLE)')
edit('display/touch_gesture_controller.cc', r'^#include "../features/music/esp32_radio.h"\n')
edit('display/touch_gesture_controller.cc', r'^    // Check if Radio is playing[^\n]*\n    auto radio =[^\n]*\n    if \(radio && radio->IsPlaying\(\)\) \{[\s\S]*?^    \}\n')
edit('display/lcd_display.cc',
     r'^//  SD MUSIC PLAYER ACCESS \(LVGL 9.x\)[\s\S]*?(?=^#ifndef M_PI)')
edit('display/lcd_display.cc',
     r'^LcdDisplay::DisplaySourceType LcdDisplay::DetectSourceFromInfo\(\) \{[\s\S]*?(?=^void LcdDisplay::SetTheme)',
     'LcdDisplay::DisplaySourceType LcdDisplay::DetectSourceFromInfo() {\n'
     '    return music_info_.empty() ? DisplaySourceType::NONE : DisplaySourceType::ONLINE;\n'
     '}\n\n')
edit('display/lcd_display.cc',
     r'^void LcdDisplay::periodicUpdateTask\(\) \{[\s\S]*?(?=^void LcdDisplay::create_canvas)',
     'void LcdDisplay::periodicUpdateTask() {}\n\n')
edit('features/music/esp32_music.cc',
     r'(?m)^    if \(music_url\.find\("\.m3u8"\) != std::string::npos\)\n'
     r'      TeoStream::Hls\(music_url, sink, active\);\n    else\n'
     r'      TeoStream::Bytes\(music_url, payload, active\);',
     '    if (music_url.find(".m3u8") != std::string::npos)\n'
     '      throw std::runtime_error("Nguồn nhạc này cần HLS; chỉ hỗ trợ MP3 HTTPS");\n'
     '    TeoStream::Bytes(music_url, payload, active);')
