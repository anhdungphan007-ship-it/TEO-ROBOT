# Lệnh tiếng Việt v2.0.2
Nói trực tiếp, tên Tèo không bắt buộc. STT phải mới và qua bảo vệ tiếng loa; máy chủ vẫn có thể nhận sai.
- Tiến lên, đi tới, tiến 5 giây; lùi lại, lùi 3 giây (lùi thủ công chỉ khi người điều khiển kiểm tra phía sau).
- Quay trái/phải, xoay trái/phải tại chỗ.
- Tốc độ cấp 1/2/3 (40/75/100%), nhanh hơn/chậm hơn.
- Đi khám phá, bật tự hành; tắt tự hành, dừng lại, dừng ngay, dừng để trò chuyện. Tiếp tục tự hành chỉ bằng lệnh mới.
- Servo quay trái/phải, servo về giữa: khi motor dừng, không tự hành.
- Kiểm tra khoảng cách, trạng thái robot: đọc trạng thái thật bằng MCP/TFT/Serial; lời AI không phải bằng chứng motor đã chạy.
- Dừng khẩn cấp; reset khóa emergency bằng nút vật lý theo hướng dẫn, không tự chạy lại.
Không dùng câu mơ hồ, kể chuyện, phát lại TTS. Không phát thông báo ECHO qua AI.

- “Bật điều khiển Wi-Fi”, “Tắt điều khiển Wi-Fi”. Dùng TFT/Serial đọc địa chỉ và mã chỉ trên mạng tin cậy.
- “Tốc độ 65%”, “Đặt tốc độ 80 phần trăm”, “Tăng thêm 5%”, “Tăng tốc độ”, “Giảm tốc độ”. 13 nấc 40–100%; tự hành giới hạn75%. Lệnh cấp1/2/3 cũ vẫn tương thích.
