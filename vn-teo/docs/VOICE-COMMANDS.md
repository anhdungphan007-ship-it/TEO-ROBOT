# Lệnh giọng nói v1.2.5 Testing

Giữ MCP motor tự nhiên: “tiến lên”, “lùi lại”, “quay trái”, “quay phải”, “tiến lên3giây”, “chạy liên tục”, “tốc độ cấp1/2/3”, “nhanh hơn/chậm hơn”, “dừng ngay”. Nói các số và từ cách nhau tự nhiên. Cấp1=40%,2=75%,3=100%; không encoder nên không khẳng định đã quay đủ góc/quãng đường.

“Servo quay trái”, “servo về giữa”, “servo quay phải”; mapping phần mềm30/90/150, cần xác nhận cách lắp. “Kiểm tra khoảng cách/trạng thái robot”, quét cảm biến khi motor dừng. Cảm biến/bảo vệ tự bật; tắt cảm biến sẽ vẫn chặn di chuyển.

“Âm lượng50phần trăm”, “tăng/giảm âm lượng”, hội thoại Việt/Anh giữ qua Xiaozhi. Không có công cụ nhạc/radio/Archive/SoundCloud trong firmware.

GPIO38 nhấn ngắn để nghe/ngắt AI, nhấn khi motor đang chạy để dừng offline, giữ2giây dừng tất cả. Đường thông thoáng không tự xóa emergency và không tự chạy lại.
