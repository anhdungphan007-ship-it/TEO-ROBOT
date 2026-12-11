# TÈO Xiaozhi VN v1.2.1 Testing

Kế thừa v1.2.0 Lightweight tại 017c8364. Bản Testing nạp APP qua USB. Giữ xác thực và cấu hình máy chủ Xiaozhi, Wi-Fi, NVS, bootloader và bảng phân vùng. Radio và cập nhật firmware từ xa vẫn được loại khỏi bản build. Stable cần xác nhận trên robot.

- Giọng nói có lệnh “Mở khóa motor” và “Khóa motor”. Mở khóa chỉ cấp quyền cho các lệnh chuyển động sau đó trong phiên điều khiển. Nút, chống đảo chiều, dữ liệu vật cản, mất kết nối và lỗi PWM giữ quyền chặn. Ba cấp 40/75/100% tại 500 Hz.
- Servo báo kết quả LEDC thực. Echo trong khoảng servo ổn định bị loại. Có Serial HELP, test servo, khoảng cách, TFT, nút và các test cũ.
- AFE không chờ khóa hàng đợi encoder, loại khung còn sót sau Stop và gửi PCM im lặng cho khung VAD xác nhận không có lời nói. Chất lượng nhận giọng và phụ âm đầu cần thử lại trên robot.
- Tìm nhạc Internet Archive giới hạn mục âm nhạc và tiêu đề. SoundCloud có đường gọi resolver HTTPS dành cho OAuth hợp lệ. Bản build chỉ truy cập được khi có application SoundCloud đã đăng ký và resolver triển khai hợp đồng mô tả trong hướng dẫn. Track yêu cầu định dạng khác MP3 báo lỗi rõ.

GitHub runner kiểm thử kỹ thuật và build. Kiểm thử cơ khí, nguồn, hội thoại thực và dịch vụ SoundCloud cần thực hiện riêng.
