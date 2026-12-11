# TÈO Xiaozhi Việt Nam v1.2.2 Testing

Nền tảng đúng tag teo-xiaozhi-vn-v1.2.0 tại 45f00b5d58e8f8a5f9f25a1a037e5d649315df26. Thay đổi chức năng tập trung vào motor và các liên động motor. Audio, AFE, servo, màn hình, cấu hình mạng, OTA, các nguồn âm thanh và bảng phân vùng lấy trực tiếp từ tag này.

- Khởi động khóa điều khiển. “Mở khóa motor”, “Mở khóa động cơ” hoặc “Unlock motor” xử lý tại STT nếu liên động an toàn cho phép. Không tự chạy khi mở khóa.
- Ba cấp 40/75/100% tại 500 Hz và 10 bit. Thay tốc độ khi đang chạy, giữ thời hạn đã đặt. PWM điều chỉnh theo hiệu chuẩn trim hiện có.
- Lệnh thường chạy liên tục hoặc theo số giây chỉ định. Lệnh đổi hướng cần dừng trước và firmware giữ dead time bảo vệ. Kiểm thử Serial giữ giới hạn riêng 40% và 10 giây.
- Phát hiện câu dừng khi STT đến, không đợi MCP. Dừng khẩn cấp khóa lại. Sau khi xử lý nguyên nhân, nút GPIO38 nhấn/thả ngắn đặt lại latch, rồi cần mở khóa lại. HC-SR04 vẫn theo chế độ bật như bản nền.
- Giữ nguyên Release và tag trước. Testing cần xác nhận robot trước khi chuyển Stable.
