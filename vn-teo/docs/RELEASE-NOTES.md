# TÈO Xiaozhi VN v1.1.4

Kế thừa v1.1.3; giữ GPIO MIC/DAC/TFT/hai motor, RSA, NVS và bootloader. Phát hành chỉ sau kiểm thử và build UbuntuESP-IDF5.5.1 thành công.

- OTA: bảng6MB đúng offset0x20000/0x620000; assets/model đã nhúng APP, không ghi0xA20000. HTTPS/RSA/SHA256/rollback, boot90s/30phút, backoff và kiểm tra bộ nhớ; hoãn khi media/motor hoạt động hoặc nguồn chưa xác nhận. Không thay bootloader/table/otadata.
- Motor: lệnh STT mới được kiểm tra và thực thi tại robot, tránh ticket MCP hết hạn khi TTS phát. Tool MCP chỉ đọc xác nhận PWM. Giữ giới hạn40%,200ms mặc định/3giây tối đa, tăng tốc mềm, nghỉ đảo chiều, mất phiên/dừngoffline; thêm thử bên trái/phải20%200ms.
- Nút GPIO38: nhấn dừng motor ngay; thả ngắn kích hoạt nghe/ngắt AI/tạm dừng media. Giữ2giây dừng motor, media và hội thoại. Không cần Internet cho dừng.
- SG90 GPIO21 và HC-SR04 TRIG39/ECHO40: cảm biến opt-in, góc30–150; đo không chặn, mất tín hiệu/<25cm dừng; quét khi motor dừng. Không tự lái.
- Media: sửa đường PCM chỉ nhận khiIdle và lỗi chuyển sample rate ra vector rỗng; hàng đợi chung hữu hạn, resample về I2S cố định. Trạng thái phát chỉ được xác nhận sau I2S chấp nhận PCM, chưa phải đo âm thanh loa.
- VOV1/2/3: nguồn HTTPS HLS chính thức; tách TS/AAC vào decoder sẵn có. Nhạc tìm từ InternetArchive với license public-domain được kiểm tra ở search và metadata; không bảo đảm tìm được bài thương mại. Không gửi token Xiaozhi tới nguồn nhạc. Pause/resume/stop/next qua MCP; lỗi nguồn không giả báo đã phát.
- Giữ MIC, AGC/gain/chẩn đoán, OpusTTS/jitter360ms, TFT tiếng Việt và testtone440/1000Hz. TFT trạng thái cập nhật khi thay đổi.

## Giới hạn rõ ràng

**Chưa triển khai AEC có tham chiếu PCM đồng bộ và wakeword offline tiếng Việt “Tèo ơi”.** MIC không bị tắt khi phát nhạc, nhưng tiếng loa có thể át MIC; dùng nút38 để tạm dừng/nghe. Không đảm bảo ngắt lời bằng giọng nói trong nhạc lớn. Chặn chuyển động khi media hoạt động để giảm nguy cơ âm thanh loa gây lệnh chạy. Chưa đo độ chính xác STT/độ trễ/acoustics trên robot.

CI chỉ chứng minh build, kiểm thử host/HAL, chữ ký, giới hạn và tích hợp. Loa, motor quay thực, servo/cảm biến, OTA/rollback/mất nguồn thực phải kiểm thử theo HARDWARE-TEST.md. Không coi đây là chứng nhận phần cứng hoạt động.
