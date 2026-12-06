# TÈO Xiaozhi Việt Nam v1.1.0 — Pre-release

Kế thừa 56816c910903ec7680110e9ffede221258fed48a và Release native v1.0.0. Upstream giữ `137deb6791a93e4571dc6e183d1c0960ed8b22af`, ESP-IDF5.5.1 Ubuntu hosted, LVGL9.3 ghim như nền.

- Giữ streaming Opus/native VAD/protocol/TLS; tự mở phiên và tự nghe lại sau TTS, thử nối lại mỗi5giây từ idle. Tắt wakeword ở runtime, không cần BOOT hằng ngày. Wi-Fi/ghép AI lần đầu vẫn theo native.
- GPIO motor4/5/6/7, LEDC thực15kHz10bit, mặc định25%, cap40%, ramp2điểm/10ms. Boot LOW; watchdog và NVS giữ nguyên. Timeout độc lập10ms, default200ms, max3giây, dead-time150ms khi đổi chiều.
- Native MCP `self.motor.execute`, `self.motor.stop`, `self.motor.get_status`. Firmware chỉ cho thực thi đúng lệnh đã phân tích từ STT thực + local VAD mới, một lần, hết hạn5giây, kiểm generation khi nhận và thực thi. Không nối dài/xếp hàng lệnh đang chạy. STOP trực tiếp ưu tiên, mất Wi-Fi/phiên/OTA/reboot dừng và xóa quyền.
- Câu được chấp nhận: tiến/tiến lên/đi thẳng/đi tới, lùi/lùi lại/đi lùi, quay/rẽ trái/phải, dừng/ngay/lại, nhanh/chậm hơn, tăng/giảm tốc; có thể thêm “Tèo ơi”, “hãy”, “nhé”, “giúp tao/tôi”; thời lượng1/2/3giây; đặt tốc độ0–40 phần trăm. Câu hỏi/phủ định/trích dẫn/câu chưa biết không cấp quyền. Đây là ngữ pháp bảo thủ, chưa phải hiểu mọi cách nói tự nhiên. Thay tốc độ chỉ ảnh hưởng lệnh tiếp theo.
- Ngăn cấp quyền khi DAC phát hoặc trong1,5giây sau playback. Không có AEC/local STOP. Chưa kiểm thử âm học; STT/VAD vẫn phụ thuộc máy chủ và môi trường, không phải xác thực danh tính người nói. Chống lặp trong một turn/queued callback/phiên cũ; không tuyên bố chống máy chủ độc hại giả STT trùng thời điểm VAD mới.
- Giữ controller thực `esp_lcd_new_panel_st7789` và profile128×160 từ v1.0, chưa xác nhận tương thích ST7735 thật. Native LVGL/font Việt + mũi tên; tiêu đề TÈO AI v1.1.0, STT/TTS, trạng thái nghe/xử lý, footer PWM riêng cập nhật khi thay đổi. Hội thoại vùng56px có thể cắt câu dài; chưa tự cuộn hội thoại dài.
- So sánh SHA256 partition thực với v1.0, kiểm assets và dung lượng. Không erase, không tự ghi NVS/robot_data, không đổi namespace cấu hình native. Ưu tiên app-only USB theo báo cáo; native v1.0 có /ota (port80) ghi slot app; chỉ dùng chuyển tiếp nếu báo cáo xác nhận cả partition/assets trùng. Chưa thử upload thật. Uploader HTTP generic bị vô hiệu sau khi lên v1.1.

Chưa thực hiện: kiểm thử phần cứng/độ trễ/âm học, tự hành/siêu âm/ron/bản đồ/Ecovacs/GitHub AutoOTA/Bluetooth nhạc/phần trăm pin; UI hiệu chỉnh motor, tự cuộn câu dài, nhận lệnh STOP khi loa phát.

Build thành công và host tests không chứng minh phần cứng, máy chủ hoặc chất lượng nhận dạng đã hoạt động. Đọc FLASH-INSTRUCTIONS.md trước khi nạp và thử bánh kê cao.
