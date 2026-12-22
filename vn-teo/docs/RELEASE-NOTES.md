# TÈO v2.0.1 – SMART AUTONOMOUS & VOICE FIX (Testing)

Base chính xác: v2.0.0-testing, ba152849210f4f9ceb2f27648598a5092584fc5b. Tiểu Trí và GPIO cố định giữ nguyên.

- Bỏ thông báo dài qua listen/detect, bỏ khóa maintenance do thông báo. Chỉ TFT và âm báo cục bộ nếu idle; không ngắt nghe/nói, tối đa một lần lúc boot.
- Tự hành mặc định OFF. 40%, nhìn giữa khi đi, 30cm phanh/né, ≤10cm bảo vệ. Quét trái/giữa/phải sau dừng; nhiều mẫu sau ổn định, quay trái/phải bằng hai cặp motor khi khoảng trống quan sát đủ, kiểm tra lại chính diện. Không lùi mù.
- Mất ECHO hoặc lối chật: dừng và giữ nhiệm vụ, chờ đo/quét lại. STOP, emergency, lỗi driver hủy nhiệm vụ. MQTT Goodbye thông thường không hủy.
- AFE: loại Feed khi processor đã dừng, thế hệ phiên để bỏ fetch cũ, reset buffer và VAD nội bộ, fetch có thời hạn; giữ gain, Opus, frame, jitter, task cũ. Chưa chứng minh nguyên nhân duy nhất hay hết ringbuffer full trên thiết bị.
- PWM đọc lại sau khoảng ổn định 30ms, khác 0 thì latch fault. Đọc thanh ghi không xác nhận dừng cơ khí.
- Serial/MCP/voice chung driver. Không cấp quyền dịch chuyển bằng lời AI. Không media, OTA mới, camera, SLAM.
- APP-only USB, không erase, active slot 0x20000 hoặc 0x620000. Không merged.bin.
- Chưa Stable, không được tự hành không giám sát. Một HC-SR04 không đo phía sau, sát sàn, mọi góc; thân robot, trượt bánh và quãng phanh cần đo thật.
