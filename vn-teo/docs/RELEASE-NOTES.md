# TÈO Xiaozhi Việt Nam 1.1.2

Kế thừa v1.1.1 f26c53f, upstream137deb6, ESP-IDF5.5.1. GPIO giữ nguyên: motor trái4/5, phải6/7; MIC17/15/16; DAC13/18/8; TFT12/11/10/9/14.

- OTA GitHub Public Stable có HTTPS, RSA manifest, SHA256, version/partition/assets/bootloader checks; boot+30phút; STT/MCP kiểm tra và yêu cầu cài khi an toàn. Không PAT/relay trong firmware.
- Giữ bootloader rollback v1.1.1 đúng hash, bỏ đánh dấu app valid quá sớm của upstream; kiểm tra sức khỏe60giây.
- TTS: giữ packet đầu trước khi vào Speaking, đợi PCM tail trước khi nghe lại; PCMqueue12, jitter360ms/fallback500ms; priority/DMA TX tăng, MIC RX giữ nguyên; generation guard loại packet cũ sau reset. Thêm thống kê packet/drop/starvation/queue. Tone1000Hz offline hiện hữu được giữ.
- Không có cảm biến điện áp: hoãn OTA đến khi xác nhận nguồn phiên/UPS. NVS/config và khóa ký cũ giữ nguyên.
- Giữ motor thật với giới hạn PWM40%, mặc định200ms/max3s và stop/timeout/session guard. Không có triển khai servo/HC-SR04 trong baseline v1.1.1 nên chưa kích hoạt; GPIO dự phòng giữ nguyên.

Chỉ CI/build và kiểm thử phần mềm. Âm thanh hết giật, OTA/mất nguồn/rollback trên robot chưa được xác minh. Chưa có wake word “Tèo ơi” offline riêng; hội thoại trực tiếp theo cơ chế native hiện có, cần Internet/Xiaozhi. Không dùng tone thành bằng chứng loa tốt.

Nạp robot có cấu hình bằng USB sparse APP hai slot, KHÔNG Erase all. Full BIN chỉ factory. Đọc FLASH-INSTRUCTIONS.md.
