# Motor v1.2.5

Giữ bộ điều khiển motorfix.1: trái4/5, phải6/7,500Hz10bit,40/75/100%,thời gian/liên tục,đổi tốc độ khi chạy,đảo chiều,watchdog/STOP/mất kết nối và Serial. Hai motor mỗi bên dùng chung tín hiệu, không điều khiển riêng từng bánh.

HC/servo mặc định hoạt động: khi đầu không nhìn giữa hoặc ECHO không hợp lệ thì chặn. Khoảng cách≤10cm dừng; >10cm hợp lệ liên tục1giây chỉ gỡ khóa vật cản, không phát lại lệnh, không xóa emergency. Cần xác nhận thắng/phanh ở tốc độ cao trên robot.

HELP, TEO_MOTOR_STATUS, TEO_MOTOR_STOP, TEO_MOTOR_TEST L/R/B 10/20/30/40 [500/1000/5000/15000 [F/R [ms]]], TEO_MOTOR_FORWARD/BACKWARD/LEFT/RIGHT [40/75/100 ms] giữ từ nền. Test Serial vẫn tuân thủ guard cảm biến và nguồn an toàn.
