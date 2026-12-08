# Bản sửa chuẩn bị sau kiểm thử v1.1.4

Người dùng xác nhận TFT hiển thị đúng câu nói nhưng PWM luôn0/0; chưa có Serial log để kết luận toàn bộ nguyên nhân trên thiết bị.

Tái hiện bằng policy v1.1.4 đã phát hành: sau VAD hợp lệ, sự kiện TTS/state Speaking tới trước STT gọi Listen(false), xóa lượt nghe và kéo dài khóa1500ms. Câu STT đúng vẫn bị từ chối. Kiểm thử hồi quy mới thất bại trên policy cũ và qua trên policy sửa.

Bản sửa cho phép giữ lượt VAD hợp lệ tối đa1giây qua thay đổi trạng thái giao diện, trước khi DAC thực sự phát. Speaker(), mất phiên, STOP, OTA và lỗi driver vẫn hủy lượt. Không nhận lệnh thiếu VAD, trễ, lặp, mơ hồ; không tự mở motor. Giữ giới hạnPWM40%,200ms/3giây, ramp/deadtime và nút dừng.

Bổ sung mã từ chối trên TFT/PWM và Serial. Telemetry chuyển sang vùng riêng; không ghi đè thanh trạng thái hội thoại từ tác vụ phần cứng.

Host safety/HAL/RSA/HTTP fault/native preparation tests đã qua. Chưa build ESP, chưa phát hành và chưa kiểm thử robot thật. Không ghi đè bản v1.1.4 đã phát hành. Cần cấp thêm lượt build vì giới hạn2fullbuild của nhiệm vụv1.1.4 đã dùng hết.
