"""Keep the pinned AFE producer, consumer and encoder transitions bounded."""
from pathlib import Path
import json
import os
import sys
from urllib.parse import urlsplit

root = Path(sys.argv[1])
audio = root / "main/audio"

def edit(path, old, new):
    source = path.read_text()
    assert source.count(old) == 1, (path, old)
    path.write_text(source.replace(old, new))

afe = audio / "processors/afe_audio_processor.cc"
head = audio / "processors/afe_audio_processor.h"
source = head.read_text()
assert "#pragma once" in source or "#define" in source
head.write_text("#include <atomic>\n#include <mutex>\n" + source)
edit(head, "    bool is_speaking_", """    std::mutex teo_feed_mutex_;
    std::atomic<unsigned> teo_epoch_{0};
    bool is_speaking_""")
edit(afe, "    if (afe_data_ == nullptr) {\n        return;\n    }\n    afe_iface_->feed", """    std::lock_guard<std::mutex> lock(teo_feed_mutex_);
    if (afe_data_ == nullptr || !IsRunning()) {
        return;
    }
    afe_iface_->feed""")
edit(afe, """    xEventGroupClearBits(event_group_, PROCESSOR_RUNNING);
    if (afe_data_ != nullptr) {""", """    std::lock_guard<std::mutex> lock(teo_feed_mutex_);
    xEventGroupClearBits(event_group_, PROCESSOR_RUNNING);
    ++teo_epoch_;
    if (afe_data_ != nullptr) {""")
edit(afe, """        auto res = afe_iface_->fetch_with_delay(afe_data_, portMAX_DELAY);
        if ((xEventGroupGetBits(event_group_) & PROCESSOR_RUNNING) == 0) {""", """        const auto epoch = teo_epoch_.load();
        auto res = afe_iface_->fetch_with_delay(afe_data_, pdMS_TO_TICKS(40));
        if (!IsRunning() || epoch != teo_epoch_.load()) {""")
edit(afe, "    while (true) {\n        xEventGroupWaitBits", """    auto output_epoch = teo_epoch_.load();
    while (true) {
        xEventGroupWaitBits""")
edit(afe, "        // VAD state change", """        if (output_epoch != epoch) {
            output_epoch = epoch;
            output_buffer_.clear();
            is_speaking_ = false;
            if (vad_state_change_callback_) vad_state_change_callback_(false);
        }
        // VAD state change""")
edit(afe, "1024 * 3, this, 3, NULL", "1024 * 3, this, 5, NULL")
# Preserve Opus cadence during confirmed silence. AFE still processes raw mic
# continuously and carries its configured VAD delay for speech onset.
edit(afe, "#include <esp_log.h>", "#include <esp_log.h>\n#include <algorithm>")
edit(afe, "            output_buffer_.insert(output_buffer_.end(), res->data, res->data + samples);", """            if (res->vad_state == VAD_SILENCE)
                output_buffer_.insert(output_buffer_.end(), samples, int16_t{0});
            else
                output_buffer_.insert(output_buffer_.end(), res->data, res->data + samples);""")


service = audio / "audio_service.cc"
source = service.read_text()
start = source.index("void AudioService::PushTaskToEncodeQueue")
end = source.index("bool AudioService::PushPacketToDecodeQueue", start)
old = "std::unique_lock<std::mutex> lock(audio_queue_mutex_);"
part = source[start:end]
assert part.count(old) == 1
part = part.replace(old, """std::unique_lock<std::mutex> lock(audio_queue_mutex_, std::defer_lock);
    if (type == kAudioTaskTypeEncodeToSendQueue) {
        if (!lock.try_lock()) {
            ++teo_afe_drops_;
            return; // Fetch must keep draining while Opus/I2S holds the queue.
        }
    } else {
        lock.lock();
    }""")
service.write_text(source[:start] + part + source[end:])

# This value is a public HTTPS resolver endpoint, never an OAuth secret.
resolver = os.environ.get("TEO_SOUNDCLOUD_RESOLVER", "").strip()
if resolver:
    url = urlsplit(resolver)
    assert (len(resolver) <= 240 and url.scheme == "https" and url.hostname
            and not any(ch.isspace() for ch in resolver)
            and not (url.username or url.password or url.query or url.fragment))
board = root / "main/boards/bread-compact-wifi-lcd"
(board / "teo_soundcloud_config.h").write_text(
    "#pragma once\n#define TEO_SOUNDCLOUD_RESOLVER " + json.dumps(resolver) + "\n")

# Large CPU-only PCM belongs in PSRAM. I2S continues to use the existing
# internal staging and DMA buffers. Never apply this to the TTS/Opus queues.
music = root / "main/features/music/esp32_music.cc"
edit(music, "auto pcm_hold=std::make_unique<int16_t[]>(2304);",
     """std::unique_ptr<int16_t, decltype(&heap_caps_free)> pcm_hold(
        static_cast<int16_t*>(heap_caps_malloc(2304 * sizeof(int16_t),
                                             MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)),
        heap_caps_free);
    if (!pcm_hold)
        throw std::runtime_error("Thiếu PSRAM cho decoder MP3");""")
edit(audio / "audio_codec.h", "    virtual void OutputData(std::vector<int16_t>& data);",
     """    virtual void OutputData(std::vector<int16_t>& data);
    void OutputMediaPcm(const int16_t* data, int samples) { Write(data, samples); }""")
service_head = audio / "audio_service.h"
service_head.write_text("#include <esp_heap_caps.h>\n" + service_head.read_text())
edit(service_head, "    bool media=false;",
     """    bool media=false;
    struct MediaFree {
        void operator()(int16_t* data) const { heap_caps_free(data); }
    };
    std::unique_ptr<int16_t, MediaFree> media_pcm;
    size_t media_samples = 0;""")
edit(service, """ std::vector<int16_t> pcm(teo_media_resampler_.OutputSize(samples, rate, output));
 const auto written = teo_media_resampler_.Convert(bytes.data(), samples, rate,
                                                    output, pcm.data(), pcm.size());
 if (!written) return;
 pcm.resize(written);
 auto task=std::make_unique<AudioTask>();task->type=kAudioTaskTypeDecodeToPlaybackQueue;task->media=true;task->timestamp=0;task->pcm=std::move(pcm);""",
     """ const auto capacity = teo_media_resampler_.OutputSize(samples, rate, output);
 if (!capacity) return;
 auto task = std::make_unique<AudioTask>();
 task->media_pcm.reset(static_cast<int16_t*>(heap_caps_malloc(
     capacity * sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
 if (!task->media_pcm) {
     TeoFull::MediaFailure("Thiếu PSRAM cho PCM media");
     return;
 }
 task->media_samples = teo_media_resampler_.Convert(bytes.data(), samples, rate,
                                                   output, task->media_pcm.get(), capacity);
 if (!task->media_samples) return;
 task->type = kAudioTaskTypeDecodeToPlaybackQueue;
 task->media = true;
 task->timestamp = 0;""")
edit(service, "auto before=TeoFull::DacCount();codec_->OutputData(task->pcm);",
     """auto before=TeoFull::DacCount();
            if (task->media)
                codec_->OutputMediaPcm(task->media_pcm.get(), static_cast<int>(task->media_samples));
            else
                codec_->OutputData(task->pcm);""")
