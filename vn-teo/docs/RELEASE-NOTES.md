# TÈO v1.2.2-motorfix.1 Testing

Nền tảng là commit phát hành v1.2.2 `4368f316bd023f8012cd8535c50c50e494dfcf90`. Chỉ cập nhật điều khiển motor, kiểm thử liên quan và đóng gói USB.

- Bỏ cờ khóa điều khiển thông thường. Bản gốc đặt lại cờ khi phiên AI đổi, khi gặp vật cản và khi dừng. PWM khởi động bằng 0. Mất phiên AI hủy chuyển động online và trình tự đang chờ. Kết nối lại chỉ nhận lệnh mới.
- MCP nhận kế hoạch có cấu trúc từ Xiaozhi khi firmware có lượt STT/VAD vận động hợp lệ. Lệnh STT đơn giản và lệnh dừng xử lý tại robot. Một lượt không thể thực hiện theo cả hai đường.
- Serial hỗ trợ tiến, lùi và xoay tại chỗ ở 40/75/100%, mặc định 40% trong 2 giây. GPIO4/5 là cặp trái, GPIO6/7 là cặp phải. Mỗi cặp điều khiển cả hai motor cùng bên theo dây đã xác nhận.
- Cảnh báo vật cản, khoảng cách hết hạn và ECHO sai được phân biệt khi guard đang bật. Nút GPIO38, dừng khẩn cấp, ramp, dead time và lỗi LEDC vẫn chặn chuyển động theo chính sách hiện có.
- Bản v1.2.2 có quét servo và chặn vật cản khi bật guard. Chức năng tự chọn đường né rồi chạy tiếp chưa có ở nền tảng này. Bản motorfix giữ cơ chế quét và chặn hiện có.

Xem `MOTOR-TEST-GUIDE.md`, `VOICE-COMMANDS.md` và `FLASH-INSTRUCTIONS.md`. Kiểm thử host và GitHub runner không đo PWM vật lý, dòng điện hay góc quay. Bản Testing cần được xác nhận trên robot thật.
