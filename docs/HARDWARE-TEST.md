# Kiểm thử phần cứng bắt buộc trước khi gọi ổn định

Trạng thái hiện tại: CHƯA THỰC HIỆN, chưa có mạch kết nối vào môi trường thử.

1. Xác nhận đúng module N16R8, chip bridge, cổng USB, nguồn và pinout. Không nối motor.
2. Nạp USB merged ở 0x0; serial báo S3, Flash thực 16 MB, PSRAM thực 8 MB. Nếu PSRAM không có firmware tiếp tục headless, Dashboard phải báo 0/chưa nhận.
3. Reboot/reset/mất điện tối thiểu 10 lần; không lặp khởi động vì thiếu LCD/mic/loa/driver/cảm biến.
4. AP WPA2, token, cấu hình Wi-Fi bằng điện thoại; sai mật khẩu vẫn quay lại AP; Wi-Fi nhà mất rồi có tự kết nối; không log password/token ra Web.
5. NTP GMT+7; tắt Internet vẫn chạy lịch nếu đã có giờ; mất điện thiếu Internet lịch phải chờ. Kiểm tra ngày trong tuần, nhắc 19:00 và retry 19:05; ack hủy retry.
6. Gửi mô phỏng, mất Dashboard phải tự dừng sau 2 giây, stop xóa đích; đo GPIO để xác nhận không đầu ra motor.
7. OTA đúng chữ ký; sai chữ ký/SHA/board/size/project/version/thiếu dữ liệu phải từ chối. Mất Wi-Fi giữa upload không đổi slot boot.
8. OTA bản panic trước 60 giây phải rollback; kiểm tra watchdog, NVS/data còn nguyên; thử ngắt nguồn trong các giai đoạn cập nhật ở điều kiện kiểm soát.
9. Đo heap/PSRAM/CPU/nhiệt/uptime 1h/8h/24h, Dashboard polling và Web upload; bản đồ lớn, NVS đầy và JSON lỗi phải không làm mất dữ liệu cũ.
10. Chỉ sau khi có motor/cảm biến và xác minh an toàn mới thiết kế GPIO, emergency stop, driver fail-safe và thử xe kê bánh khỏi sàn. Chống rơi phải độc lập ưu tiên cao.
