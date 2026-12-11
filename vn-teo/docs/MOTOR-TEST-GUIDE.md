# Serial 115200

Kê bánh lên, chỉ thử các mức cao khi có người giám sát và có thể dừng bằng GPIO38. Gửi từng dòng, đợi motor dừng giữa các lần thử. Theo dõi dòng, sụt áp và nhiệt độ trước khi chạy lâu.

```text
TEO_MOTOR_TEST B 40 500 F 5000
TEO_MOTOR_TEST B 75 500 F 5000
TEO_MOTOR_TEST B 100 500 F 5000
TEO_MOTOR_TEST B 40 500 R 5000
TEO_MOTOR_STOP
```

L/R/B chọn bánh. Trên 40% giới hạn mỗi phép thử Serial tối đa 5000 ms. GPIO38 luôn dừng. Khoảng cách ban đầu 25/40/60 cm chỉ để thử và cần đo quãng đường dừng. `TEO_SERVO_REVERSE 1` đảo góc quét trái/phải trong phiên; `TEO_SERVO_REVERSE 0` khôi phục. Chỉ cấu hình lúc motor dừng. Kiểm tra cơ khí ở 30/90/150 độ. Góc quay robot là ước lượng theo thời gian.

## Serial v1.2.1 tại 115200

Mỗi lệnh kết thúc bằng Enter. Gõ `HELP` để thấy danh sách trong firmware.

| Lệnh | Kiểm tra |
|---|---|
| `TEO_MOTOR_TEST L 40 500 F 1000`, `TEO_MOTOR_TEST R 40 500 F 1000` | Thử riêng từng bánh |
| `TEO_MOTOR_TEST B 40 500 F 5000` | Hai bánh tiến |
| `TEO_MOTOR_TEST B 75 500 F 5000`, `TEO_MOTOR_TEST B 100 500 F 5000` | Thử có giám sát, đo dòng, sụt áp và nhiệt L298N |
| `TEO_MOTOR_STOP`, `TEO_MOTOR_STATUS` | Dừng ngay, đọc trạng thái |
| `TEO_SERVO_TEST 90`, `TEO_SERVO_TEST 30`, `TEO_SERVO_TEST 150` | Kiểm tra servo. Đưa về 90 trước khi test motor |
| `TEO_SERVO_REVERSE 1`, `TEO_SERVO_REVERSE 0` | Đổi chiều quét logic |
| `TEO_RANGE_TEST`, `TEO_BUTTON_STATUS`, `TEO_TFT_TEST` | Đọc HC-SR04, nút GPIO38, hiển thị mẫu |
| `TEO_MIC_TEST`, `TEO_DAC_TEST 440`, `TEO_DAC_TEST 1000` | Ghi thử mic, phát âm thử DAC |
| `TEO_MEMORY`, `TEO_SYSTEM_STATUS`, `TEO_RAM_STATUS`, `TEO_TASK_STATUS`, `TEO_AUDIO_STATUS`, `TEO_MEDIA_STATUS` | Chẩn đoán hệ thống |

Giọng nói thử lần lượt “Mở khóa motor”, “Tốc độ 1”, “Tiến 5 giây”, “Dừng lại”. Mất kết nối, dừng khẩn cấp hoặc lệnh khóa sẽ yêu cầu mở khóa lại. Kiểm tra bánh thật và log PWM riêng.
