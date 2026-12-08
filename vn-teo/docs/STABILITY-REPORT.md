# v1.1.5 — kết quả phần mềm, không thay cho kiểm thử robot

## Lỗi xác định trong mã v1.1.4

- Bộ đệm AAC được cấp4096byte nhưng phép tính copy cho phép8192byte. Khi còn4000byte và nhận thêm2048byte, bản cũ có thể ghi vượt heap. Sửa cấp8192, kiểm tra AppendFits trước memcpy; kiểm thử canary/ASan/UBSan bao gồm sát biên, quá biên và kích thước sai.
- AAC có thể trả consumed=0: vòng while cũ không tiến triển. Sửa lấy thêm dữ liệu nếu frame thiếu; từ chối vòng kẹt/consumed vượt giới hạn/output buffer quá lớn. Không tắt watchdog.
- Luồng media chờ đủ dữ liệu kể cả HTTP thất bại trước byte đầu; điều kiện chờ không xét dừng. Sửa predicate dùng chung và kiểm thử HTTP-done/cancel lúc buffer rỗng. Bỏ detach khi còn dùng decoder/buffer; Stop chỉ giải phóng sau join.
- Play worker trước đây có thể thoát bởi ngoại lệ cấp phát mà không thu hồi buffer. Thêm RAII cho input/PCM, catch tại worker và các vòng audio, giới hạn admission RAM, bounded redirect/read. AAC output buffer được trả bộ nhớ khi đóng. Lỗi media dừng motor, thu hồi media PCM và đưa yêu cầu trở về nghe lên main task.
- VAD hợp lệ bị xóa khi TTS header/state đổi trước STT. Giữ lượt hợp lệ tối đa1giây qua state header, nhưng DAC Speaker(), STOP/mất phiên vẫn hủy. Test policy cũ thất bại, policy sửa qua. Thêm nhích tới/lùi một chút/chạy chậm, giữ câu phủ định/hỏi/mơ hồ bị từ chối. PWM thật được log khi ramp/timer cập nhật, không xác nhận bánh quay.

## So sánh v1.1.3

Giữ Opus hội thoại, jitter360ms/fallback500ms, early packet và drain-tail, I2S/GPIO/volume/gain/NVS của nền v1.1.3. Không viết lại giao thức hay thay máy chủ/GPT-5. Các thay đổi tập trung đường media thêm ở v1.1.4 và lỗi vòng đời ở upstream. Thêm kết thúc TTS an toàn khi10giây không có gói mới và toàn bộ hàng đợi đã rỗng.

## TFT

Hình khối LVGL, timer80ms, chỉ thay vùng mắt/miệng khi thông số đổi; không GIF/FFT hay task vẽ riêng. Một dòng cuối màn hình, UTF8 Việt/Anh, chữ ngắn căn giữa, chữ dài scroll circular phải→trái. Miệng lấy envelope PCM thực đã được I2S chấp nhận, không giả lập bằng đồng hồ TTS. Chưa đo âm thanh loa vật lý. Lỗi motor có ưu tiên hiển thị5giây; OTA có ưu tiên cao nhất. Khoảng cách/tên nhạc ở telemetry khi không có câu mới.

## OTA

Giữ nguyên hardware marker, bảng6MB và digest, public key/RSA canonicalv3, assets nhúng cùng digest, bootloader pin. Package chạy nguyên predicate Compatible() lấy từ policy của Releasev1.1.4 với manifest1.1.5 đã ký bằng Secret cũ. OTA-COMPATIBILITY.json là kết quả từ manifest thật, không fixture thay thế. Không ghi bootloader/partition/NVS/otadata/assets. Release Stable chỉ xuất bản sau các bước kiểm tra.

## Giới hạn

Các kiểm thử phần mềm không chứng minh hết mọi crash, chất lượng STT hoặc hoạt động cơ khí/âm thanh/OTA trên thiết bị thật. Cần chạy các ca HARDWARE-TEST.md. Không tích hợp AEC/wakeword/camera/SD hoặc nguồn nhạc mới. Việc nghe khi loa lớn vẫn có giới hạn; dùng nút38 để ngắt/tạm dừng và nghe.
