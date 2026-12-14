# Kiểm thử v1.2.4 trên Tèo

Serial 115200, HELP. Nâng bánh khỏi sàn, test trái/phải/hai cặp; GPIO38 phải cắt PWM và hủy lệnh. Kiểm tra mất Wi-Fi, mất phiên, echo cũ, servo không đủ góc và ngắt dây ECHO. Khu thử bằng phẳng, tránh mép/cầu thang, không để xe tự vận hành thiếu giám sát.

| Lệnh | Công dụng |
|---|---|
| TEO_MOTOR_TEST L 40 500 F 2000 / R / B | Kiểm tra bánh trái, phải, cả hai |
| TEO_MOTOR_HIGH_CONFIRM WHEELS_LIFTED | Cho phép một bài test 75/100% tối đa hai giây trong 10 giây |
| TEO_MOTOR_TEST B 75 500 F 2000 / B 100 500 F 2000 | Kiểm tra duty sau xác nhận |
| TEO_MOTOR_STATUS, TEO_MOTOR_STOP | Trạng thái và dừng |
| TEO_SERVO_TEST 10/30/90/150/170 | Đặt góc trong giới hạn đã hiệu chỉnh |
| TEO_SERVO_CAL [min max min_us max_us] | Đọc cấu hình hoặc lưu NVS khi đã xác minh cơ khí |
| TEO_SERVO_SCAN, TEO_SERVO_STOP, TEO_SENSOR_STATUS | Quét, dừng, đọc cảm biến |
| TEO_NAV_START, TEO_NAV_STOP, TEO_NAV_STATUS, TEO_SCAN_STATUS | AUTO và mẫu đo |
| TEO_DISPLAY_TEST, TEO_DISPLAY_STATUS, TEO_DISPLAY_MODE name | Hệ thống, chu kỳ cập nhật và đổi trang |
| TEO_MEMORY, TEO_AUDIO_STATUS, TEO_SYSTEM_STATUS | So sánh heap, stack và âm thanh |

Thử ngưỡng phanh từng cấp trước khi cân nhắc 10/20/30 cm. Thử HLS, MP3, nút stop, hội thoại/AFE và chuyển trang lặp. Chưa xác minh phiên phần cứng.
