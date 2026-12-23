# Kiểm thử motor và tự hành v2.0.2
Kê bánh, ngắt nguồn motor khi nạp. Khi có người giám sát, thử 40%, tránh cầu thang/người/vật nuôi. Không tắt bảo vệ.
1. Serial115200: TEO_MOTOR_STATUS, TEO_SENSOR_STATUS, TEO_SCAN_STATUS, TEO_RAM_STATUS, TEO_AUTO_STATUS. Sau boot AUTO OFF và PWM 0. ECHO40 qua chia áp.
2. TEO_MOTOR_FORWARD 40 1000, TEO_MOTOR_BACKWARD 40 1000 (kê bánh), TEO_MOTOR_LEFT 40 400, TEO_MOTOR_RIGHT 40 400; xác nhận chiều hai bên và PWM 0 sau deadline. TEO_MOTOR_STOP bất cứ lúc nào.
3. TEO_AUTO_START. Đưa vật ở 30–47cm tùy PWM: phanh, quét 30/90/150, chọn hướng; ≤10cm ngừng ngay. Không đủ khoảng trống: đứng yên, chờ, quét lại. Bỏ vật -> tự đánh giá mới. Thử mất ECHO bằng vật hấp thụ phản xạ, không tháo dây khi đang cấp điện. Lùi chỉ khi thỏa điều kiện đoạn vừa tiến, tối đa 2s.
4. TEO_AUTO_STOP, nút vật lý, dừng khẩn cấp: PWM cả bốn về 0, nhiệm vụ OFF; không tự chạy sau khi bỏ vật cản. Thử mất Wi-Fi khi tự hành trong vùng an toàn.
5. Thử nói khi tự hành; dừng để trò chuyện rồi lệnh tiếp tục mới. Xác nhận không có thông báo Detect dài hay maintenance do sensor.
6. Ghi log RAM free/min/largest, AFE ringbuffer, MIC RMS/Peak/clipping, số task trước/sau 10–30 phút. Không khẳng định hết lỗi audio khi chưa đo.
Không encoder/IMU: không khẳng định xoay đúng góc. STM PWM readback chỉ là thanh ghi, không là phép đo bánh xe.

## Bổ sung v2.0.2
TEO_SPEED 40..100 (bước 5); TEO_WEB_ON/OFF. Trước khi đặt xuống sàn, kê bánh, kiểm tra nhả nút/mất Wi-Fi/mất ECHO/STOP; lùi tối đa 2s chỉ theo điều kiện và không lặp. Không dùng gần bậc thang. Đo quãng phanh ở từng PWM, theo dõi RAM khi nói và web cùng lúc. Khắc phục nguồn servo nếu màn hình còn sọc.
