"""Small guarded patches applied after the unchanged v1.0 native profile."""
from pathlib import Path
import shutil,sys
root=Path(__file__).resolve().parents[1];vn=Path(sys.argv[1]).resolve()
def edit(path,old,new,count=1):
 p=vn/path;s=p.read_text();assert s.count(old)==count,(path,old,s.count(old));p.write_text(s.replace(old,new))
board='main/boards/bread-compact-wifi-lcd'
for name in ['teo_motor.h','teo_motor.cc','teo_motor_policy.h']:shutil.copy(root/'profile'/name,vn/board/name)
# Board sources are already collected by native CMake; keep upstream pinned.
edit('CMakeLists.txt','2.0.5.06-teo.1','1.1.0')
edit(board+'/compact_wifi_board_lcd.cc','// No sample lamp: GPIO18 is PCM5102A LRCK.','TeoMotor::Init();\n        TeoMotor::RegisterTools();')
edit(board+'/compact_wifi_board_lcd.cc','#include "mcp_server.h"','#include "mcp_server.h"\n#include "teo_motor.h"')
for path in ['main/application.cc','main/mcp_server.cc','main/audio/codecs/no_audio_codec.cc','main/display/lcd_display.cc']:
 p=vn/path;p.write_text('#include "boards/bread-compact-wifi-lcd/teo_motor.h"\n'+p.read_text())
# Observe actual DAC writes, including notification sounds and queued playback after tts.stop.
edit('main/audio/codecs/no_audio_codec.cc','int NoAudioCodec::Write(const int16_t* data, int samples) {','int NoAudioCodec::Write(const int16_t* data, int samples) {\n    TeoMotor::Speaker();')
# Validate the turn generation at receipt AND again when the native scheduled tool runs.
edit('main/mcp_server.cc','    app.Schedule([this, id, tool_iter, arguments = std::move(arguments)]() {','    const bool teo_movement = tool_name == "self.motor.execute";\n    const auto teo_ticket = TeoMotor::Ticket();\n    if (teo_movement) arguments.AddProperty(Property("_teo_ticket", kPropertyTypeString, std::to_string(teo_ticket)));\n    app.Schedule([this, id, tool_iter, teo_movement, teo_ticket, arguments = std::move(arguments)]() {\n        if (teo_movement && !TeoMotor::ValidTicket(teo_ticket)) { ReplyError(id, "Stale motor turn rejected"); return; }')
edit('main/application.cc','    callbacks.on_vad_change = [this](bool speaking) {','    callbacks.on_vad_change = [this](bool speaking) {\n        TeoMotor::Vad(speaking);')
edit('main/application.cc','    protocol_->OnNetworkError([this](const std::string& message) {','    protocol_->OnNetworkError([this](const std::string& message) {\n        TeoMotor::Session(false);')
edit('main/application.cc','    protocol_->OnAudioChannelOpened([this, codec, &board]() {','    protocol_->OnAudioChannelOpened([this, codec, &board]() {\n        TeoMotor::Session(true);')
edit('main/application.cc','    protocol_->OnAudioChannelClosed([this, &board]() {','    protocol_->OnAudioChannelClosed([this, &board]() {\n        TeoMotor::Session(false);')
edit('main/application.cc','                ESP_LOGI(TAG, ">> %s", text->valuestring);','                TeoMotor::Stt(text->valuestring);\n                ESP_LOGI(TAG, ">> %s", text->valuestring);')
edit('main/application.cc','                    display->SetChatMessage("user", message.c_str());','                    display->SetStatus("Đang xử lý");\n                    display->SetChatMessage("user", message.c_str());')
edit('main/application.cc','    device_state_ = state;','    device_state_ = state;\n    TeoMotor::Listen(state == kDeviceStateListening);\n    if (state == kDeviceStateUpgrading || state == kDeviceStateFatalError || state == kDeviceStateWifiConfiguring) TeoMotor::Session(false);')
# No wakeword/BOOT needed. Native auto-stop streaming resumes after TTS.
edit('main/application.cc','audio_service_.EnableWakeWordDetection(true);','audio_service_.EnableWakeWordDetection(false);',count=3)
edit('main/application.cc','audio_service_.EnableWakeWordDetection(audio_service_.IsAfeWakeWord());','audio_service_.EnableWakeWordDetection(false);')
edit('main/application.cc','display->SetStatus(Lang::Strings::LISTENING);','display->SetStatus("Tèo đang nghe");')
edit('main/application.cc','display->SetChatMessage("system", SystemInfo::GetUserAgent().c_str());','display->SetChatMessage("system", "TÈO AI v1.1.0\\nĐang khởi động");')
edit('main/application.cc','void Application::Reboot() {','void Application::Reboot() {\n    TeoMotor::Session(false);')
edit('main/application.cc','bool Application::UpgradeFirmware(Ota& ota, const std::string& url) {','bool Application::UpgradeFirmware(Ota& ota, const std::string& url) {\n    TeoMotor::Session(false);\n    ESP_LOGW(TAG, "TEO matching firmware: use verified app-only USB package");\n    return false;')
# Suppress idle sleep: this version intentionally remains available for voice.
edit('main/application.cc','bool Application::CanEnterSleepMode() {','bool Application::CanEnterSleepMode() {\n    return false; // TEO always-listening mode, explicit power switch.\n')
edit('main/application.h','    bool has_server_time_ = false;','    bool teo_ready_ = false;\n    int64_t teo_retry_at_ = 0;\n    bool has_server_time_ = false;')
edit('main/application.cc','    bool protocol_started = protocol_->Start();','    bool protocol_started = protocol_->Start();\n    teo_ready_ = true; // OpenAudioChannel retries native transport after initial Start failure.')
edit('main/application.cc','            clock_ticks_++;','''            clock_ticks_++;
            if (teo_ready_ && protocol_ && !WifiStation::GetInstance().IsConnected() &&
                (device_state_ == kDeviceStateListening || device_state_ == kDeviceStateSpeaking || device_state_ == kDeviceStateConnecting)) {
                TeoMotor::Session(false);
                protocol_->CloseAudioChannel();
                SetDeviceState(kDeviceStateIdle);
            }
            // Retry only from idle; native WifiStation owns Wi-Fi reconnection.
            const auto teo_now = esp_timer_get_time();
            if (teo_ready_ && protocol_ && device_state_ == kDeviceStateIdle && teo_now >= teo_retry_at_) {
                teo_retry_at_ = teo_now + 5000000;
                if (!WifiStation::GetInstance().IsConnected()) {
                    TeoMotor::Session(false);
                    Board::GetInstance().GetDisplay()->SetStatus("Mất Wi-Fi");
                } else {
                    SetDeviceState(kDeviceStateConnecting);
                    if (protocol_->IsAudioChannelOpened() || protocol_->OpenAudioChannel()) {
                        SetListeningMode(kListeningModeAutoStop);
                    } else {
                        TeoMotor::Session(false);
                        SetDeviceState(kDeviceStateIdle);
                        Board::GetInstance().GetDisplay()->SetStatus("Kết nối lại AI");
                    }
                }
            }''')
# Native font/layout; add a dedicated footer without replacing the display pipeline.
edit('main/display/lcd_display.h','    lv_obj_t* status_bar_ = nullptr;','    lv_obj_t* teo_motor_label_ = nullptr;\n    lv_timer_t* teo_motor_timer_ = nullptr;\n    std::string teo_motor_text_;\n    lv_obj_t* status_bar_ = nullptr;')
edit('main/display/lcd_display.cc','LcdDisplay::~LcdDisplay() {','LcdDisplay::~LcdDisplay() {\n    if (teo_motor_timer_) lv_timer_delete(teo_motor_timer_);')
# Patch only the non-WeChat native layout selected in the TEO sdkconfig.
edit('main/display/lcd_display.cc','    /* Content */\n    content_ = lv_obj_create(container_);','''    auto teo_title = lv_label_create(container_);
    lv_label_set_text(teo_title, "TÈO AI v1.1.0");
    lv_obj_set_width(teo_title, width_);
    lv_obj_set_style_text_align(teo_title, LV_TEXT_ALIGN_CENTER, 0);
    /* Content */
    content_ = lv_obj_create(container_);''')
edit('main/display/lcd_display.cc','    lv_obj_set_size(emoji_box_, LV_SIZE_CONTENT, LV_SIZE_CONTENT);','    lv_obj_set_size(emoji_box_, LV_SIZE_CONTENT, 28);')
edit('main/display/lcd_display.cc','    lv_label_set_long_mode(chat_message_label_, LV_LABEL_LONG_WRAP); // Set to word-wrap mode','    lv_obj_set_height(chat_message_label_, 56);\n    lv_label_set_long_mode(chat_message_label_, LV_LABEL_LONG_WRAP); // Bounded wrapped conversation')
edit('main/display/lcd_display.cc','    /* Status bar */\n    network_label_ = lv_label_create(status_bar_);','''    teo_motor_label_ = lv_label_create(container_);
    lv_obj_set_size(teo_motor_label_, width_, 32);
    lv_label_set_long_mode(teo_motor_label_, LV_LABEL_LONG_WRAP);
    lv_label_set_text(teo_motor_label_, "Đã dừng\\nPWM T:0 P:0%");
    teo_motor_timer_ = lv_timer_create([](lv_timer_t* timer) {
        auto self = static_cast<LcdDisplay*>(lv_timer_get_user_data(timer));
        auto text = TeoMotor::Status();
        // Only the compact two-line summary. Full truthful status remains in MCP.
        auto first = text.find('\\n');
        auto second = first == std::string::npos ? first : text.find('\\n', first + 1);
        if (second != std::string::npos) text.resize(second);
        if (text != self->teo_motor_text_) {
            self->teo_motor_text_ = text;
            lv_label_set_text(self->teo_motor_label_, text.c_str());
        }
    }, 100, this);
    /* Status bar */
    network_label_ = lv_label_create(status_bar_);''')
# Package rejects WeChat layout for this compact 128x160 profile.
# Include motor direction arrows in the generated native Vietnamese font.
print('PASS TEO v1.1 native hooks: session/VAD/STT/DAC/OTA, independent safety driver, bounded TFT')

# STOP bypasses the main-loop queue, and therefore outranks any queued move.
edit('main/mcp_server.cc','void McpServer::DoToolCall(int id, const std::string& tool_name, const cJSON* tool_arguments) {','void McpServer::DoToolCall(int id, const std::string& tool_name, const cJSON* tool_arguments) {\n    if (tool_name == "self.motor.stop" || tool_name == "self.auto.stop") { TeoMotor::Stop(); }')
# Native HTTP OTA bypasses Application::UpgradeFirmware. Disable this unvalidated
# generic uploader in v1.1, including assets upload; v1.0 can still receive this app.
edit('main/ota_server.cc','esp_err_t OtaServer::Start(int port) {','esp_err_t OtaServer::Start(int port) {\n  return ESP_ERR_NOT_SUPPORTED; // No generic upload server for custom TEO motor firmware.')
