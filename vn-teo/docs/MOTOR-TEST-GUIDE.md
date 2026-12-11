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
