# TÈO — Xiaozhi Việt Nam 1.0.0 (thử nghiệm)

Nguồn native streaming: https://github.com/IOT-AI-VN/xiaozhi-esp32_vietnam tại commit 137deb6791a93e4571dc6e183d1c0960ed8b22af. Image version 2.0.5.06-teo.1; build GitHub-hosted Ubuntu, ESP-IDF v5.5.1.

- Giữ pipeline streaming Opus/WebSocket, VAD, nhận dạng/phản hồi, màn hình và provisioning native. Không chờ ghi âm 5 giây kiểu Dashboard test TÈO.
- Profile ESP32-S3 N16R8 Flash16MB DIO, Octal PSRAM8MB; INMP441 RX trái I2S1 chân17/15/16; PCM5102A TX I2S0 chân13/18/8, PCM mono nhân đôi L/R.
- TFT SPI128x160 chân12/11/10/9/14, clock10MHz; font LVGL có ký tự tiếng Việt dựng từ DejaVu Sans, kèm giấy phép.
- Gỡ lamp mẫu GPIO18 xung đột DAC LRCK; không khởi tạo LED NC, SD, touch hoặc cảm biến chưa lắp. Motor4/5/6/7 giữ LOW từ app_main, không có tool chuyển động.
- Giữ vùng dữ liệu NVS/robot_data; bỏ tự erase NVS khi lỗi. **Bảng phân vùng app/assets thay đổi**, bắt buộc chuyển bằng 5 file USB, không dùng OTA TÈO cũ. Firmware mới có thể yêu cầu nhập Wi-Fi/ghép thiết bị vì namespace native khác.
- Máy chủ mặc định tenclass/xiaozhi.me, không chứa tài khoản/token cá nhân. Chặn tự cài firmware generic máy chủ để giữ profile chân tùy chỉnh.

## Sửa lỗi build
Lần build đầu dừng ở `lv_image_cache_resize`: mã LCD dùng API LVGL9.3 nhưng dependency resolution đã trộn thêm LVGL9.6. Ghim duy nhất source LVGL9.3.0 official commit c033a98afddd65aaafeebea625382a94020fe4a7 bằng local override; giữ nguyên API và kiểm tra nguồn trước build. Không thay GPIO hoặc tăng watchdog để che lỗi.

Lượt kế tiếp đã qua LVGL và phát hiện ba lỗi upstream ở application.cc: `AudioStreamPacket` phải dùng `payload.size()`, âm báo `OGG_NOTIFY` không tồn tại, và `SendText` là protected. Đã sửa bằng API wrapper gửi JSON, âm báo có sẵn và snapshot boolean trước callback bất đồng bộ để tránh giữ con trỏ JSON hết hạn.

## Phạm vi
Đây là firmware giọng nói Xiaozhi Việt Nam thay thế bản test giọng nói TÈO, **không kèm Dashboard/motor/bản đồ/lịch/Auto OTA GitHub TÈO**. Dữ liệu cũ được giữ ở flash để khôi phục bằng sparse firmware tương ứng.

Wake word mặc định upstream “Ni hao Xiao zhi”, chưa có “Tèo ơi” offline. Kiểm tra hội thoại bằng nút BOOT. DAC cần loa có ampli. Chưa đo độ trễ, thử TLS/WSS tài khoản thực, MIC/loa, hướng/màu TFT, boot hoặc tốc độ trên xe; CI chỉ xác nhận biên dịch và cấu trúc gói, không bảo đảm nhanh nhất hoặc phần cứng đã hoạt động.

## Tải và nạp
Khuyến nghị **teo-xiaozhi-vn-1.0.0-usb.zip**, đọc FLASH-INSTRUCTIONS.md. Không Erase all. Bảng offset trong FLASH-OFFSETS.json lấy từ kết quả build thật; SHA256SUMS.txt xác minh từng file. App BIN riêng chỉ dùng sau khi có đúng partition/assets bản này.
