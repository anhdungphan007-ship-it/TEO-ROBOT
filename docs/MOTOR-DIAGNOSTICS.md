# Firmware 0.3.0-diag1 — hai motor và đèn

## Nguyên nhân xác định trong mã nguồn

Các endpoint cũ `/api/command` và `/api/lab` cập nhật Lab mô phỏng bốn bánh. Chúng không ghi GPIO/LEDC; nhấn nút mô phỏng không thể làm quay motor thật. Dashboard đang mở hiển thị nhãn Virtual Lab v0.2.0; nhãn HTML này không đủ xác định phiên bản binary đang chạy, cần `/api/status` hoặc nhận diện qua bản sao Flash. Chưa có Serial đo được từ ESP32 trong phiên làm việc này. Chưa kết luận lỗi nguồn, driver hoặc dây.

## Đấu dây đã xác nhận bởi người dùng

| Driver motor | ESP32-S3 | Vai trò |
|---|---|---|
| IN1 (INT1) | GPIO1 | motor sau, chiều dương |
| IN2 (INT2) | GPIO2 | motor sau, chiều âm |
| IN3 (INT3) | GPIO10 | motor trước, chiều dương |
| IN4 (INT4) | GPIO42 | motor trước, chiều âm |

Đây là hai motor, mỗi motor dùng hai ngõ điều khiển cầu H. Không phải bốn motor độc lập. Chưa xác nhận GPIO đèn nên giữ -1 và khóa; có hỗ trợ cấu hình GPIO4/5 sau kiểm tra thực tế. Không tự gán chân đèn.

## Thay đổi firmware

- Adapter motor thật đã được giữ trong `vehicle_service.cpp`, map GPIO khóa bằng static_assert. PWM 1 kHz, 8 bit, cap 50%. Chỉ cập nhật duty khi thay đổi; xóa nhánh đối nghịch trước khi cấp nhánh đang chạy.
- Lệnh HTTP `test_motor` thử riêng motor 0=sau hoặc 1=trước, direction=-1/1, pwm=10..50, duration_ms=100..400, session và sequence tăng. Không ghi lại tốc độ test vào NVS. Giữ toàn bộ arming, STOP, replay barrier, thời gian chết đổi chiều và giới hạn xung trước.
- Phải dừng motor trước mỗi test; không có tự chạy test sau nạp và không đưa test tool cho AI.
- `/api/vehicle` hiển thị GPIO1/2/10/42, channel, applied_percent, duty_readback, sample_level, peak duty, motor_initialized, safety_ready, last_pwm_error, lệnh gần nhất, số lệnh nhận/từ chối và lý do khóa.
- Peak ghi lại xung ngắn cho tới lệnh drive/test kế tiếp. Thanh ghi duty không chứng minh dạng sóng/điện áp thật. sample_level chỉ là một mẫu tức thời PWM sau khi bật bộ đệm đầu vào GPIO; không chứng minh motor quay.
- Serial 115200 ghi boot mapping, RX HTTP/MCP action/result/reason, lỗi timer/channel/duty và các bước ramp PWM, dừng/thời hạn. Không log token, mật khẩu hay nội dung request thô.
- Dashboard có mục test từng motor, hiển thị chẩn đoán và phân biệt mô phỏng cũ. Không chỉ sửa HTML.

## Build và nạp ASUS

Tải source nhánh `fix/two-motor-diagnostics`, giải nén và mở `START-ASUS.cmd` trên ASUS. Helper chỉ lắng nghe loopback có token + Origin; chỉ có inspect/backup/build/flash/monitor. Không tự cài toolchain hoặc đổi môi trường máy. ESP32 nối cổng COM/UART qua USB, nguồn motor/đèn ngắt, bánh kê. Người dùng phải xác nhận điều kiện vật lý trên trang helper.

Inspect nhận diện đúng COM; backup Flash16MB trước build. Chỉ cho firmware project `teo-robot-n16r8`, phân vùng tương thích; giữ mode flash quan sát được. Chỉ ghi app vào OTA slot chưa chạy, verify trước switch; không erase bootloader/NVS/bản đồ. Nếu đang là image Xiaozhi khác nguồn, helper dừng thay vì ghi đè.

## Trạng thái kiểm thử

Dashboard JavaScript đã parse thành công. Đã thêm các ca C++ test_motor: khóa mặc định, sai tham số, PWM cap, chỉ một trục, không đổi cấu hình, không test khi đang chạy, replay, timeout trước và STOP. Chưa chạy C++ tests, chưa build ESP-IDF hoặc flash trong phiên này do chưa có helper ASUS đang chạy. Cần kiểm chứng Serial sau nạp rồi mới cấp nguồn motor để thử từng trục. Không phát hành bản final hoặc tuyên bố motor hoạt động khi chưa quan sát phần cứng.
