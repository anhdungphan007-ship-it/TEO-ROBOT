# TÈO v2.0.0 — AUTONOMOUS ROBOT — TESTING

Nền mã v1.2.5 commit 9cb1f3212b31d94dad6860872a7324f99d5aeda3, giữ upstream Tiểu Trí đã ghim, tất cả GPIO, NVS và bảng phân vùng. Không camera, SLAM, radio, nhạc, OTA mới.

- Boot dừng; bật bằng “Tèo, đi khám phá”, “Bật tự hành” hoặc TEO_AUTO_START. Tốc độ tự hành 40%, PWM chung GPIO4/5/6/7, 500Hz/10bit; xung tiến có watchdog 250ms, quay tại chỗ có giới hạn 400ms.
- 30cm dừng và quét servo 30/150 độ khi bánh dừng; hai mẫu ECHO mới mỗi bên, chọn hướng xa hơn nếu trên 30cm, trở về 90 độ và chờ xác nhận trước quay. Sau quay, xác nhận mới trước tiến. Tối đa 3 lần đổi hướng liên tiếp nếu chưa tìm thấy khoảng trống. Không tự lùi; ECHO lỗi hoặc quá 350ms, ngưỡng 10cm, nút hoặc lỗi driver dừng. Không tự chạy lại sau lỗi/dừng.
- Khi đang tự hành, hội thoại/đóng phiên mạng bình thường không điều khiển motor tự hành; lệnh dừng để trò chuyện, tắt tự hành hoặc dừng khẩn cấp hủy quyền chạy. Chỉ bắt đầu lại khi người dùng cho phép. MCP start chỉ xác nhận một lệnh STT trực tiếp đã cấp quyền, MCP stop dừng ngay; không giao việc quyết định hướng cho AI.
- Serial: TEO_AUTO_START, TEO_AUTO_STOP, TEO_AUTO_STATUS, TEO_SENSOR_STATUS, TEO_SCAN_STATUS, TEO_MOTOR_STATUS, TEO_RAM_STATUS. Task hardware hiện hữu xử lý state machine, timer motor hiện hữu kiểm tra bảo vệ. Không thêm task module.
- Release USB-only/testing, app-only là cách nạp ưu tiên. merged.bin chỉ dành phục hồi, ghi đè vùng NVS; sao lưu Flash 16MB trước, không dùng merged.bin cập nhật thường.

Chưa thử robot thật: phải kiểm tra chiều trái/phải thực của servo và motor, khoảng phanh, góc quay, độ trượt, dòng tải, heap thực, hội thoại khi chạy và phản ứng mất ECHO. Một HC-SR04 không quan sát được mọi phía, vật mềm/nhỏ, chân bàn hoặc mép cầu thang; không để robot chạy gần bậc thang hoặc không có giám sát. Không đánh dấu Stable.
