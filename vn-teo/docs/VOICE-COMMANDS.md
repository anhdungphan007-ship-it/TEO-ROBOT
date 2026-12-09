# Câu lệnh v1.1.6

- “Tèo, cập nhật phần mềm đi.” / “Tèo ơi, kiểm tra bản cập nhật.”
- Thiết lập nguồn một lần khi đúng: “UPS duy trì nguồn ổn định cho cập nhật”. Tool self.ota.ups_confirm có thể thu hồi xác nhận. Không có đo điện áp.
- “Tiến lên”, “nhích tới”, “lùi một chút”, “quay trái”, “quay phải”, “dừng ngay”; “tiến lên2giây” cần nói rõ tách từ. Mặc định200ms, tối đa3giây.
- “Tăng tốc”, “chạy chậm”, “đặt tốc độ30 phần trăm” (nói cách số và từ); giới hạn0–40%.
- “Move forward”, “go backward”, “turn left”, “turn right”, “stop now”, “speed up”, “slow down”.
- “Thử motor trái”, “thử motor phải”. Tool motor chỉ xác nhận thực thi GPIO/PWM, không xác nhận chuyển động vật lý.
- “Mở VOV1”, “mở VOV2”, “mở VOV3”; có thể yêu cầu AI dùng tool radio hiện có.
- “Phát nhạc Mozart” qua tool tìm public-domain Archive; “phát URL MP3…” qua tool URL. Không bảo đảm mọi bài thương mại có nguồn hợp pháp.
- “Tạm dừng nhạc”, “phát tiếp”, “dừng nhạc”, “bài tiếp theo”, chỉnh âm lượng qua tool audio hiện có.
- “Servo quay trái”, “servo quay phải”, “servo về giữa” khi đã bật/lắp; cảm biến/scan dùng tool hiện có.

Không có wake word offline/AEC. Nhấn GPIO38 để ngắt tiếng hoặc nhạc và nghe; nhấn khi đang chạy để dừng, giữ2giây dừng mọi thứ. Lệnh mơ hồ/negation/câu hỏi/tiếng loa và turn đã dùng bị từ chối cho chuyển động. Chờ hết cooldown tiếng loa trước lệnh motor.
