# TÈO Xiaozhi VN v1.1.8 – bản kiểm thử

Kế thừa Release nháp v1.1.7 tại commit e4084f1aae263236ad1a647e2f23016d09563725.

- Media khi thiếu RAM sẽ thử đóng kênh hội thoại và đợi ứng dụng xác nhận đã hoàn thành trước khi đo lại. Giữ ngưỡng 65.536 byte RAM nội, khối 16.384 byte và vùng dự trữ DMA 64 KiB. Nếu vẫn thiếu, báo lỗi trên TFT và trở lại hội thoại. MCP trả trạng thái đã nhận yêu cầu. Chỉ log đường phát khi I2S nhận PCM.
- OTA đợi xác nhận pause thay vì dùng trạng thái idle làm bằng chứng. Kiểm tra lại RAM trước khi tải. Giữ HTTPS, RSA, SHA256, phân vùng, nguồn xác nhận và rollback.
- Serial thử riêng từng bên với `TEO_MOTOR_TEST L 20 500`, hoặc R, duty 20/30/40%, tần số 500/1000/5000/15000 Hz. LEDC readback xác nhận cấu hình timer. Dùng oscilloscope nếu cần đo chân GPIO. Tối đa 500 ms, giữ GPIO38, ramp và giới hạn công suất.
- Giữ jitter, gain và sơ đồ phần cứng. Nhãn chẩn đoán đọc phiên bản từ app descriptor.

Log v1.1.7 cho thấy RAM nội trước media 55.823–56.695 byte, lúc OTA 62.055–62.183 byte. Chưa có số RAM runtime v1.1.8 trên thiết bị. Khả năng đạt ngưỡng và mục tiêu 80 KiB, phát VOV/MP3, motor quay, và OTA qua Wi-Fi vẫn cần thử thiết bị. v1.1.7 chỉ tìm và tải nếu client hiện tại vượt được ngưỡng 65.536 byte và firmware đã có trên Stable. Sửa mã v1.1.8 không thay đổi client đang chạy.

Nạp kiểm thử chỉ APP BIN vào slot đang boot theo log mới nhất: ota_0 ở 0x20000, ota_1 ở 0x620000. Tắt Erase All.
