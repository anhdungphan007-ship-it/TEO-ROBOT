# TÈO Xiaozhi VN v1.2.4 Testing

Nền trực tiếp v1.2.2 (4368f316). Bốn motor đồng bộ theo cặp trái/phải qua hai driver chung GPIO4/5/6/7. Không tự chạy khi boot, nối lại mạng hoặc nhả nút. Lệnh cần đúng lượt STT, liên động cảm biến và trạng thái khóa. Nhấn GPIO38 dừng tại chỗ; khóa khẩn cấp chỉ xóa bằng thao tác nút.

AUTO điều chỉnh PWM theo dữ liệu trước mặt. Quét luân phiên từng góc trong lúc dừng ngắn, về giữa rồi đọc mới trước khi đi. Không dùng thời hạn 450 ms cố định hay dùng echo cạnh làm bằng chứng đường trước trống. Chưa có số đo phanh để cho phép xe chạy lúc sensor xoay cạnh. Ngưỡng Testing 25/35/45 cm. Servo lưu giới hạn đã duyệt vào NVS, mặc định bảo thủ 30–150°.

TFT 18 cấu hình hình học, radar, motor, đồng hồ UTC+7, hệ thống, trạng thái và trang nhạc cơ bản. Giữ codec AAC, HLS và MP3. Bỏ các lệnh đài. HLS AAC gọi qua self.media.play_hls. SoundCloud thật chờ URL có quyền và thử trên robot. Không có OTA mới.

Xem V124-ACCEPTANCE.md để biết phần thiếu, giới hạn và phép đo phần cứng. Giữ Testing.
