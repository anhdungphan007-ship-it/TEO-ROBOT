# RAM changes in 1.2.0

The HLS 2048-byte read buffer moved to a bounded, checked PSRAM allocation. It is reused across segments and released when playback stops or fails. Existing HTTP URL buffers and compressed chunks already use PSRAM. The new media converter avoids the previous resampler handle/workspace and the input PCM copy. The output PCM queue is still bounded. No blanket TLS, stack, DMA or LVGL migration was applied. No new ESP32 runtime RAM gain has been measured.
