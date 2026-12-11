# Kiểm thử motor qua Serial 115200

Kê bánh lên. Gửi từng lệnh kèm xuống dòng và đợi dừng giữa mỗi lần thử.

```text
TEO_MOTOR_TEST L 40 500 F
TEO_MOTOR_TEST L 40 15000 F
TEO_MOTOR_TEST R 30 1000 R
TEO_MOTOR_TEST B 20 5000 F
TEO_MOTOR_STOP
```

L/R/B chọn trái/phải/cả hai. F/R chọn tiến/lùi. Duty 10/20/30/40%. Tần số 500/1000/5000/15000 Hz. Mỗi xung tối đa 500 ms và có ramp. GPIO38 dừng khẩn. LEDC readback là trạng thái timer. Đo xung tại INT1/2/3/4 để xác nhận mức chân. Sử dụng lệnh STOP để kiểm tra mức thấp tĩnh. Số đo PWM hoặc log không chứng minh bánh quay. Giữ tần số chạy mặc định đến khi có kết quả thử cùng duty trên phần cứng.
