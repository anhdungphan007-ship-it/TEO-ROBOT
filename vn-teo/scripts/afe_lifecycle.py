"""Narrow patch to pinned upstream AFE. Preserve DSP, gain, frame sizes, tasks and callbacks."""
from pathlib import Path
import hashlib
def patch(main):
    p=main/'audio/processors/afe_audio_processor.cc'
    h=p.with_suffix('.h')
    assert hashlib.sha256(p.read_bytes()).hexdigest()=='2862dda118a4113f0ad771c4a501ef1bdf7dba18366bb555d24b904a958730f5'
    assert hashlib.sha256(h.read_bytes()).hexdigest()=='ed79f89161349f8b25d8f359726aea253d9e82edf1b4ceb2f71451ec42eef6b9'
    s=p.read_text()
    def replace(a,b):
        nonlocal s
        assert s.count(a)==1,a
        s=s.replace(a,b)
    replace('void AfeAudioProcessor::Feed(std::vector<int16_t>&& data) {\n    if (afe_data_ == nullptr) {',
            'void AfeAudioProcessor::Feed(std::vector<int16_t>&& data) {\n    std::lock_guard<std::mutex> lock(lifecycle_mu_);\n    if (afe_data_ == nullptr || !IsRunning()) {')
    replace('void AfeAudioProcessor::Start() {\n    xEventGroupSetBits',
            'void AfeAudioProcessor::Start() {\n    std::lock_guard<std::mutex> lock(lifecycle_mu_);\n    if (IsRunning()) return;\n    ++generation_;\n    xEventGroupSetBits')
    replace('void AfeAudioProcessor::Stop() {\n    xEventGroupClearBits',
            'void AfeAudioProcessor::Stop() {\n    std::lock_guard<std::mutex> lock(lifecycle_mu_);\n    ++generation_;\n    xEventGroupClearBits')
    replace('        afe_iface_->reset_buffer(afe_data_);\n    }\n}', '        afe_iface_->reset_buffer(afe_data_);\n    }\n    output_buffer_.clear();\n    if (is_speaking_) {\n        is_speaking_ = false;\n        if (vad_state_change_callback_) vad_state_change_callback_(false);\n    }\n}')
    replace('''        auto res = afe_iface_->fetch_with_delay(afe_data_, portMAX_DELAY);
        if ((xEventGroupGetBits(event_group_) & PROCESSOR_RUNNING) == 0) {
            continue;
        }''','''        uint32_t generation;
        {
            std::lock_guard<std::mutex> lock(lifecycle_mu_);
            if (!IsRunning()) continue;
            generation = generation_;
        }
        // Fetch without the lifecycle lock: feed must be able to produce input.
        auto res = afe_iface_->fetch_with_delay(afe_data_, pdMS_TO_TICKS(30));
        std::unique_lock<std::mutex> lock(lifecycle_mu_);
        if (!IsRunning() || generation != generation_) continue;''')
    replace('''            if (res != nullptr) {
                ESP_LOGI(TAG, "Error code: %d", res->ret_value);
            }
            continue;''','''            if (res != nullptr) {
                ESP_LOGI(TAG, "Error code: %d", res->ret_value);
            }
            lock.unlock();
            vTaskDelay(1);
            continue;''')
    p.write_text(s)
    s=h.read_text().replace('#include <functional>','#include <functional>\n#include <mutex>\n#include <cstdint>').replace('    EventGroupHandle_t event_group_', '    std::mutex lifecycle_mu_;\n    uint32_t generation_ = 0;\n    EventGroupHandle_t event_group_')
    h.write_text(s)
