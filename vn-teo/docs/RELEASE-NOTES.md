# TÈO Xiaozhi VN v1.2.3 Testing

Nền v1.2.2 Testing tại commit 4368f316. Motor chờ lệnh, tự chuẩn bị servo và HC-SR04 trước khi đi. Tốc độ 1/2/3 và phần trăm tùy chọn, thay trong khi đang chạy bằng lệnh thoại. Dừng khẩn cấp vẫn khóa đến khi GPIO38 nhấn/thả. Không mở lại radio. USB app-only, không ghi bảng phân vùng.

AUTO_NAVIGATION tiến theo đoạn ngắn, dừng bánh để quét 9 góc, chọn hành lang có hai kết quả lân cận và kiểm tra lại trước khi chạy. Không dùng điểm cũ thay cho quan sát phía trước. Không tự lùi. Dừng nếu hết đường, echo không hợp lệ, mất phiên AI hoặc bảo vệ khác kích hoạt. AUTO chạy cấp 1.

Servo có hướng trái/phải đã đảo và hiệu chỉnh Serial cho mỗi lần boot. Mặc định 30°–150° để thử cơ khí, 10°–170° chỉ sau hiệu chỉnh. Ngưỡng Testing 25/35/45 cm cần đo quãng đường phanh. Các giá trị thấp hơn chưa được xác nhận trên robot.

Màn hình giữ LVGL và draw buffer nền. Các trang FACE, CONVERSATION, RADAR, MOTOR, CLOCK, MUSIC, SYSTEM, WARNING, SLEEP và AUTO dùng lại widget. Radar dùng echo thật và làm mờ mẫu cũ. Đồng hồ hiển thị UTC+7 khi đã đồng bộ. Không suy ra phần trăm pin, tiến độ nhạc hoặc thời tiết. Giao diện nhạc cơ bản giữ MP3 hiện có. Bản này chưa có điều khiển đèn nền.

Kết quả phần mềm và linker nằm trong BUILD-REPORT.json, size-components.txt và size-files.txt. Cần xác nhận phần cứng trước Stable. Chưa có số đo đỉnh SRAM, tốc độ khung hình và quãng phanh trên robot.
