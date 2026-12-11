# Kiểm thử motor v1.2.2

Serial 115200, mỗi lệnh kết thúc bằng Enter. Gõ `HELP` để xem lệnh trong firmware.

| Lệnh | Kiểm tra |
|---|---|
| `TEO_MOTOR_STATUS` | Khóa hiện tại, PWM đặt, thời gian còn lại, kết quả lần chạy |
| `TEO_MOTOR_TEST L 40 500 F 1000` | Bánh trái tiến một giây |
| `TEO_MOTOR_TEST R 40 500 F 1000` | Bánh phải tiến một giây |
| `TEO_MOTOR_TEST B 40 500 R 1000` | Hai bánh lùi một giây |
| `TEO_MOTOR_STOP` | Dừng ngay và khóa lại điều khiển giọng nói |

Thử giọng nói khi bánh kê khỏi mặt đất. Nói “Mở khóa motor”, kiểm tra log `da_mo_khoa`, nói “Tiến 5 giây”, rồi thử đổi “Tốc độ 2” trong lúc chạy. Thử “Dừng khẩn cấp” trong khi đang chạy và xác nhận PWM về 0. Lệnh mở khóa tiếp theo phải bị chặn đến khi đặt lại latch bằng nút GPIO38. Kiểm tra mất kết nối, vật cản khi HC-SR04 đã bật, chế độ chạy liên tục và nút dừng vật lý.

| Cấp tốc độ | Duty đăng ký LEDC trước trim |
|---|---:|
| 1 · 40% | 409 |
| 2 · 75% | 767 |
| 3 · 100% | 1023 |

Motor dùng timer 0, kênh 0–3, 500 Hz ở chế độ thường. Servo dùng timer 1, kênh 4, 50 Hz. Các con số đăng ký PWM không xác nhận chuyển động bánh. Kiểm tra dòng và nhiệt độ driver khi lên cấp 2/3.
