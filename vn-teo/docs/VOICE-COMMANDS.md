# Lệnh giọng nói v1.2.5 Testing

Giữ MCP motor tự nhiên: “tiến lên”, “lùi lại”, “quay trái”, “quay phải”, “tiến lên3giây”, “chạy liên tục”, “tốc độ cấp1/2/3”, “nhanh hơn/chậm hơn”, “dừng ngay”. Nói các số và từ cách nhau tự nhiên. Cấp1=40%,2=75%,3=100%; không encoder nên không khẳng định đã quay đủ góc/quãng đường.

“Servo quay trái”, “servo về giữa”, “servo quay phải”; mapping phần mềm30/90/150, cần xác nhận cách lắp. “Kiểm tra khoảng cách/trạng thái robot”, quét cảm biến khi motor dừng. Cảm biến/bảo vệ tự bật; tắt cảm biến sẽ vẫn chặn di chuyển.

“Âm lượng50phần trăm”, “tăng/giảm âm lượng”, hội thoại Việt/Anh giữ qua Xiaozhi. Không có công cụ nhạc/radio/Archive/SoundCloud trong firmware.

GPIO38 nhấn ngắn để nghe/ngắt AI, nhấn khi motor đang chạy để dừng offline, giữ2giây dừng tất cả. Đường thông thoáng không tự xóa emergency và không tự chạy lại.

## v2.0.1
- “Tiến lên”, “đi lùi”: 2 giây; “quay trái”, “quay phải”: 1 giây. “Tiến 3 giây”; “quay trái liên tục” chỉ khi thật sự yêu cầu.
- “Tốc độ 1/2/3” (40/75/100%), “tăng tốc độ”, “đặt tốc độ 60%”.
- “Đi khám phá đi”, “tự đi chơi đi”, “bật tự hành”; “tắt tự hành”, “dừng ngay”, “dừng khẩn cấp”. Dừng khẩn cấp chỉ reset bằng thao tác nút vật lý rõ ràng.
- Tự hành chạy 40%, không blind reverse. Trạng thái xác nhận PWM, không xác nhận tốc độ bánh vì chưa có encoder.
