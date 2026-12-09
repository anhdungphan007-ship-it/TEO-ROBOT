# Kiểm thử trên robot v1.1.6 — CHƯA THỰC HIỆN

1. Mở Serial115200; giữ log riêng tư, che SSID/MAC/token trước khi chia sẻ. Ghi phiên bản/reset reason/PSRAM8MB, TEO116 heap/largest/stack và TTS packet/drop/starvation. Test10 câu ngắn,5 câu dài,20 lượt liên tiếp. Đánh dấu thời điểm hết nói/STT/text/PCM đầu để phân biệt mạng/server/firmware.
2. DAC: test tone1000Hz bằng tool chẩn đoán hiện có; MIC: bản ghi WAV và metrics/clipping/gain. Nghe loa thật, không chỉ nhìn I2S count. Không đổi GPIO.
3. MP3 URL public-domain trực tiếp; tìm “Mozart” trên Archive; kiểm tra PCM counter, pause/resume/next/stop, GPIO38 interrupt rồi tiếp tục hội thoại. Một bài cụ thể không tồn tại trong public-domain phải báo lỗi.
4. VOV1/2/3 từng đài5phút; khi thất bại lấy HTTP/decoder log. Ngắt Wi-Fi lúc phát; không được reset, phải giải phóng và kết nối lại. Chuyển AI↔media nhiều lần.
5. Kê bánh khỏi sàn, nguồn motor riêng GND chung. Thử trái/phải ở giới hạn hiện tại, nói tiến/lùi/quay/dừng/tăng giảm tốc. Đối chiếu STT parsed/accepted/reason/PWM và chuyển động thật. PWM khác0 không chứng minh bánh đã quay. GPIO38 nhấn phải dừng ngay offline; giữ2s dừng tất cả. Không tự tăng PWM vượt40%.
6. SG90/HC chỉ bật khi đã đấu đúng, ECHO qua chia áp. Test30/90/150°, khoảng cách và ngưỡng25cm; rút cảm biến phải fail closed khi guard bật, không treo chat.
7. Kiểm tra mắt/miệng/chữ Việt/Anh chạy một dòng, không ảnh hưởng tiếng. Tên nhạc vàOTA% phải từ trạng thái thật.
8. OTA:1.1.5→1.1.6 qua Wi-Fi; lưu UPS đúng thực tế; kiểm tra một câu lệnh ở1.1.6 khi có Stable mới hơn. Thử thiếu nguồn xác nhận, mạng mất,manifest/sig/SHA/version/layout sai. Không ngắt điện khi đang ghi nếu chưa có quy trình phục hồi. Kiểm tra giữ tài khoản/WiFi/NVS. Rollback cần phép thử bản lỗi có kiểm soát và slot cũ tốt, chưa được kiểm chứng ở đây.

Đây là hướng dẫn, không phải biên bản pass phần cứng.
