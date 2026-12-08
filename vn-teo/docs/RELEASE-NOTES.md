# TÈO Xiaozhi Việt Nam v1.1.5 — Stability, display & motor

Kế thừa v1.1.4; giữ GPIO, tài khoản/máy chủ Xiaozhi/GPT-5, cấu hình Wi-Fi/NVS, RSA và bảng6MB. Không xóa Release cũ.

- Sửa heap overflow AAC4KB/8KB, giới hạn decoder/output, chờ buffer rỗng khi HTTP lỗi, thu hồi worker/decoder/buffer và lỗi cấp phát. Giữ đường Opus/I2S/jitter hội thoại nền v1.1.3; lỗi media trở về nghe qua main task. Không báo đã phát nếu chưa có PCM tới I2S.
- Sửa lượt STT bị hủy bởi TTS header; giữ VAD/echo/session/STOP/timeout, tăng tốc mềm và giới hạn40%/200ms mặc định/3giây tối đa. Thêm nhích tới/lùi một chút/chạy chậm; log PWM thực và lý do từ chối. Chưa có encoder.
- Khuôn mặt nhẹ: mắt chớp/liếc, biểu cảm, miệng theo PCM đã gửi I2S. Chỉ một dòng dưới, chữ dài chạy phải→trái; Việt/Anh; tên nhạc/khoảng cách/trạng thái/OTA.
- Nút38 đã hỗ trợ nhấn ngắn nghe/ngắt AI/tạm dừng nhạc; motor chạy thì nhấn dừng ngay, giữ2giây dừng tất cả. Servo21, HC-SR04 TRIG39/ECHO40, bảo vệ25cm khi bật cảm biến được giữ nguyên.
- Auto OTA Stable tương thích policy v1.1.4: giữ marker, public key, assets/table digest, bootloader. OTA-COMPATIBILITY.json được sinh từ manifest ký thật. Ưu tiên Wi-Fi; không cần USB cho thiết bị v1.1.4 tương thích. Vẫn cần nguồn ổn định và motor/media dừng.

Đã kiểm thử phần mềm/host và cấu hình build; chưa kiểm chứng robot thật, âm thanh loa, chuyển động, flash OTA hoặc rollback thực tế. Không thêm nguồn nhạc, AEC, wakeword, SD, camera hoặc dịch vụ mới. Chi tiết: STABILITY-REPORT.md và HARDWARE-TEST.md.
