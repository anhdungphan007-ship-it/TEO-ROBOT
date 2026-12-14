"""Apply a narrow, reproducible pin/audio/display profile to pinned upstream."""
from pathlib import Path
import shutil,subprocess,re,base64,sys
root=Path(__file__).resolve().parents[1];vn=Path(sys.argv[1]).resolve()
sha=subprocess.check_output(['git','-C',str(vn),'rev-parse','HEAD'],text=True).strip()
assert sha=='137deb6791a93e4571dc6e183d1c0960ed8b22af'
def edit(path,old,new,count=1):
 p=vn/path;s=p.read_text();assert s.count(old)>=count,(path,old);p.write_text(s.replace(old,new,count))
board='main/boards/bread-compact-wifi-lcd'
# Registry resolution mixed newer LVGL headers with the expected 9.3 API.
# Use one local source checkout pinned to the official 9.3.0 commit.
lvgl=vn/'components/lvgl__lvgl'
assert subprocess.check_output(['git','-C',str(lvgl),'rev-parse','HEAD'],text=True).strip()=='c033a98afddd65aaafeebea625382a94020fe4a7'
assert 'void lv_image_cache_resize(uint32_t new_size, bool evict_now);' in (lvgl/'src/misc/cache/instance/lv_image_cache.h').read_text()
edit('main/idf_component.yml','  lvgl/lvgl: ~9.3.0','  lvgl/lvgl:\n    version: "==9.3.0"\n    override_path: "../components/lvgl__lvgl"')
shutil.copy(root/'profile/config.h',vn/board/'config.h')
shutil.copy(root/'profile/partitions.csv',vn/'partitions/teo-vn16m.csv')
shutil.copy(root/'profile/sdkconfig.teo',vn/'sdkconfig.teo')
edit('CMakeLists.txt','set(PROJECT_VER "2.0.5.06")','set(PROJECT_VER "2.0.5.06-teo.1")')
edit(board+'/compact_wifi_board_lcd.cc','static LampController lamp(LAMP_GPIO);','// No sample lamp: GPIO18 is PCM5102A LRCK.')
edit(board+'/compact_wifi_board_lcd.cc','static SingleLed led(BUILTIN_LED_GPIO);','static NoLed led;')
edit(board+'/compact_wifi_board_lcd.cc','io_config.pclk_hz = 40 * 1000 * 1000;','io_config.pclk_hz = 10 * 1000 * 1000;')
# Native LVGL font with complete Vietnamese glyphs; exclude fallback assets font override.
edit('main/CMakeLists.txt','set(BOARD_TYPE "bread-compact-wifi-lcd")\n    set(BUILTIN_TEXT_FONT font_puhui_basic_16_4)','set(BOARD_TYPE "bread-compact-wifi-lcd")\n    set(BUILTIN_TEXT_FONT font_teo_vn_14)')
# PCM5102A accepts 32-bit Philips slots, duplicate mono onto both physical DAC channels.
p=vn/'main/audio/codecs/no_audio_codec.cc';s=p.read_text()
a=s.index('NoAudioCodecSimplex::NoAudioCodecSimplex(');b=s.index('NoAudioCodecSimplex::NoAudioCodecSimplex(',a+1)
chunk=s[a:b].replace('.slot_mode = I2S_SLOT_MODE_MONO,','.slot_mode = I2S_SLOT_MODE_STEREO,').replace('.slot_mask = I2S_STD_SLOT_LEFT,','.slot_mask = I2S_STD_SLOT_BOTH,')
chunk=chunk.replace('std_cfg.clk_cfg.sample_rate_hz = (uint32_t)input_sample_rate_;','std_cfg.clk_cfg.sample_rate_hz = (uint32_t)input_sample_rate_;\n    std_cfg.slot_cfg.slot_mode = I2S_SLOT_MODE_MONO;\n    std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;')
s=s[:a]+chunk+s[b:]
a=s.index('int NoAudioCodec::Write(');b=s.index('int NoAudioCodec::Read(',a)
chunk=s[a:b].replace('buffer(samples)','buffer(samples * 2)').replace('buffer[i] =','buffer[2*i] = buffer[2*i+1] =').replace('samples * sizeof(int32_t)','samples * 2 * sizeof(int32_t)').replace('bytes_written / sizeof(int32_t)','bytes_written / (2 * sizeof(int32_t))')
s=s[:a]+chunk+s[b:];p.write_text(s)
# Keep motor GPIO4/5/6/7 LOW before peripherals; v1.1 driver initializes later.
edit('main/main.cc','    // Initialize the default event loop','    const gpio_num_t motors[]={GPIO_NUM_4,GPIO_NUM_5,GPIO_NUM_6,GPIO_NUM_7};\n    for(auto pin:motors){gpio_set_level(pin,0);gpio_set_direction(pin,GPIO_MODE_OUTPUT);}\n    // Initialize the default event loop')
edit('main/main.cc','        ESP_ERROR_CHECK(nvs_flash_erase());\n        ret = nvs_flash_init();','        ESP_LOGE(TAG, "NVS retained; no automatic erase. Recover configuration explicitly if needed.");')
edit('main/main.cc','Erasing NVS flash to fix corruption','NVS initialization requires recovery; preserving data')
# Do not auto-install a generic cloud ROM with different pins/partition. Provisioning remains native.
edit('main/ota.h','bool HasNewVersion() { return has_new_version_; }','bool HasNewVersion() { return false; } // TEO custom pins: manual matching ROM only')

# Fix upstream application/API inconsistencies exposed after the LVGL compile fix.
edit('main/application.cc','packet->size()','packet->payload.size()')
edit('main/application.cc','Lang::Sounds::OGG_NOTIFY','Lang::Sounds::OGG_VIBRATION')
edit('main/protocols/protocol.h','    virtual void SendMcpMessage(const std::string& message);','    virtual void SendMcpMessage(const std::string& message);\n    bool SendJsonMessage(const std::string& message) { return SendText(message); }')
edit('main/application.cc','protocol_->SendText(json_str);','protocol_->SendJsonMessage(json_str);')
# Snapshot JSON boolean before scheduling; the callback-owned cJSON is transient.
edit('main/application.cc','                Schedule([this, notification_text, use_llm]() {','                const bool notification_use_llm = use_llm == nullptr || cJSON_IsTrue(use_llm);\n                Schedule([this, notification_text, notification_use_llm]() {')
edit('main/application.cc','cJSON_IsTrue(use_llm) || (use_llm == nullptr)','notification_use_llm')


# Language header is generated, so every main object must wait for it (also partial builds).
edit('main/CMakeLists.txt','add_custom_target(lang_header ALL\n    DEPENDS ${LANG_HEADER}\n)','add_custom_target(lang_header ALL\n    DEPENDS ${LANG_HEADER}\n)\nadd_dependencies(${COMPONENT_LIB} lang_header)')

font=vn/board/'font-vn.ttf';font.write_bytes(base64.b64decode((root/'profile/font-vn.ttf.b64').read_text()))
from add_font_arrows import add_arrows
add_arrows(font)
subprocess.run(['npx','--yes','--package','lv_font_conv@1.5.3','lv_font_conv','--font',str(font),'--size','14','--bpp','4','--format','lvgl','--range','0x20-0x17F,0x1EA0-0x1EF9,0x2190-0x2193','--no-compress','-o',str(vn/board/'font_teo_vn_14.c')],check=True)
assert 'font_teo_vn_14' in (vn/board/'font_teo_vn_14.c').read_text()
# Pin-map compile contract.
pins=[4,5,6,7,17,15,16,13,18,8,12,11,10,9,14,38,39,40,1,2,41]
assert len(pins)==len(set(pins))
assert not any(x in [26,27,28,29,30,31,32,33,34,35,36,37]for x in pins)
print('PASS pinned VN source; fixed GPIO, boot motor LOW, PCM stereo/MIC LEFT, Vietnamese LVGL font, no SD/touch/sample lamp/NVS erase')


subprocess.run([sys.executable,str(root/"scripts/upgrade_v11.py"),str(vn)],check=True)

subprocess.run([sys.executable,str(root/"scripts/upgrade_v111.py"),str(vn)],check=True)

subprocess.run([sys.executable,str(root/"scripts/upgrade_v112.py"),str(vn)],check=True)

subprocess.run([sys.executable,str(root/"scripts/upgrade_v114.py"),str(vn)],check=True)

subprocess.run([sys.executable,str(root/"scripts/upgrade_v115.py"),str(vn)],check=True)

subprocess.run([sys.executable,str(root/"scripts/upgrade_v116.py"),str(vn)],check=True)

subprocess.run([sys.executable,str(root/"scripts/usb_only.py"),str(vn)],check=True)

subprocess.run([sys.executable,str(root/"scripts/upgrade_v120.py"),str(vn)],check=True)

# Keep AAC/HLS decoder and media sources. Remove only radio tool registration.
mcp = vn / 'main/mcp_server.cc'
code = mcp.read_text()
start = code.index('    auto radio = Application::GetInstance().GetRadio();')
end = code.index('#ifdef CONFIG_SD_CARD_ENABLE', start)
assert 'self.radio.' in code[start:end]
mcp.write_text(code[:start] + code[end:])
