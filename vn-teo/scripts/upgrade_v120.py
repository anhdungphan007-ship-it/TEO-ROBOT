"""Fix observed media resampler fault and keep AFE fetch responsive."""
from pathlib import Path
import shutil
import sys

vn = Path(sys.argv[1])
root = Path(__file__).resolve().parents[1]
board = vn / 'main/boards/bread-compact-wifi-lcd'
shutil.copy(root / 'profile/teo_pcm_rate.h', board)
header = vn / 'main/audio/audio_service.h'
s = header.read_text()
s = '#include "../boards/bread-compact-wifi-lcd/teo_pcm_rate.h"\n' + s
s = s.replace('    OpusResampler teo_media_resampler_;\n    int teo_media_rate_=0;',
              '    teo::PcmRate teo_media_resampler_;\n    std::mutex teo_output_power_mutex_;\n'
              '    std::atomic<unsigned> teo_afe_drops_{0};')
header.write_text(s)
path = vn / 'main/audio/audio_service.cc'
s = path.read_text()
old = 'if(!TeoFull::MediaReady()||bytes.empty()||bytes.size()%2||rate<8000||rate>96000)return;'
assert old in s
s = s.replace(old, '''if (!TeoFull::MediaReady()) return;
 if (bytes.empty() || bytes.size() % sizeof(int16_t) || !teo::PcmRate::Valid(rate)) {
   TeoFull::MediaFailure("Khung PCM hoặc sample rate nguồn không hợp lệ");
   return;
 }''')
a = s.index(' std::vector<int16_t> pcm(', s.index('void AudioService::PushMediaPcm'))
b = s.index(' auto task=', a)
s = s[:a] + ''' const auto samples = bytes.size() / sizeof(int16_t);
 const int output = codec_->output_sample_rate();
 if (!teo::PcmRate::Valid(output) || samples > teo::PcmRate::MaxInputSamples) {
   TeoFull::MediaFailure("Khung PCM hoặc sample rate DAC ngoài giới hạn");
   return;
 }
 std::vector<int16_t> pcm(teo_media_resampler_.OutputSize(samples, rate, output));
 const auto written = teo_media_resampler_.Convert(bytes.data(), samples, rate,
                                                    output, pcm.data(), pcm.size());
 if (!written) return;
 pcm.resize(written);
''' + s[b:]
old = 'void AudioService::ClearMediaPcm(){std::lock_guard<std::mutex> l(audio_queue_mutex_);'
assert old in s
s = s.replace(old, 'void AudioService::ClearMediaPcm(){std::lock_guard<std::mutex> media(teo_media_mutex_);teo_media_resampler_.Reset();std::lock_guard<std::mutex> l(audio_queue_mutex_);')
a = s.index('void AudioService::AudioOutputTask()')
b = s.index('void AudioService::OpusCodecTask()', a)
output = s[a:b]
old = '        if (!codec_->output_enabled()) {'
assert old in output
output = output.replace(old, '''        std::unique_lock<std::mutex> power_lock(teo_output_power_mutex_);
        if (TeoFull::BlocksConversation() && !task->media) {
            teo_output_busy_ = false;
            audio_queue_cv_.notify_all();
            continue;
        }
''' + old, 1)
s = s[:a] + output + s[b:]
old = '    if (output_elapsed > AUDIO_POWER_TIMEOUT_MS && codec_->output_enabled()) {'
assert old in s
s = s.replace('    auto output_elapsed =', '''    std::unique_lock<std::mutex> power_lock(teo_output_power_mutex_, std::try_to_lock);
    if (!power_lock.owns_lock()) return;
    auto output_elapsed =''', 1)
s = s.replace(old, '    if (!TeoFull::MediaActive() && output_elapsed > AUDIO_POWER_TIMEOUT_MS && codec_->output_enabled()) {')
a = s.index('if(!audio_queue_cv_.wait_for(lock,std::chrono::milliseconds(250)')
b = s.index('\n', a)
s = s[:a] + '''if (type == kAudioTaskTypeEncodeToSendQueue &&
        (service_stopped_ || audio_encode_queue_.size() >= MAX_ENCODE_TASKS_IN_QUEUE)) {
        const auto dropped = ++teo_afe_drops_;
        if ((dropped & 63U) == 1U)
            ESP_LOGW(TAG, "AFE downstream queue full; dropped=%u", dropped);
        return;
    }
    ''' + s[a:b] + s[b:]
assert 'teo_media_rate_' not in s
path.write_text(s)
