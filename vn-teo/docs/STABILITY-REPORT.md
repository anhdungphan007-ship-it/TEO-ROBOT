# Báo cáo ổn định v1.1.6

## Đã xác minh từ mã

1. URL media trước đây luôn gọi Radio::PlayUrl (AAC), kể cả MP3. Đã chuyển tool URL MP3 sang Music::StartStreaming (Helix).
2. FFT cũ vẫn có thể khởi tạo task dù giao diện đã đổi sang face. MakeAudioBuffFFT chỉ malloc lần đầu; FeedAudioDataFFT memcpy kích thước mới không kiểm tra dung lượng, và StopFFT có force-delete tác vụ. Bản TÈO vô hiệu hóa riêng đường FFT không còn dùng; face/PCM mouth tiếp tục hoạt động.
3. PCM I2S gọi thông báo đầu tiên có string/mutex/UI; đã đưa sang Control task bằng atomic flag.
4. Producer encode/decode có chờ vô hạn; đã thêm thời hạn250ms và điều kiện shutdown để phục hồi.
5. VAD chỉ xử lý onset, nên onset nằm trong cooldown có thể bỏ cả lệnh. Refresh từ trạng thái VAD thực mỗi khối MIC; turn đã xử lý không được cấp lại.
6. OTA STT trước đây phụ thuộc motor Fresh; đã tách OTA khỏi VAD movement grant. Yêu cầu thủ công dừng motor/media và đưa AI về idle trước TLS, giữ mọi gate tài nguyên/nguồn/layout.
7. NVS Settings dùng ESP_ERROR_CHECK khi ghi; thao tác ghi mới/OTA đã chuyển API fallible để không abort vì NVS lỗi.

## So sánh với v1.1.3

Giữ pinned upstream137deb6, cấu hình I2S/DMA/MIC/DAC/sdkconfig và jitter360ms/max500ms. v1.1.4 thêm media/sensor, v1.1.5 thêm face/guard/exception handling. Không nâng toolchain/thư viện hay tăng heap/buffer tùy tiện. Các thay đổi v116 tập trung bỏ đường FFT và công việc không cần thiết khỏi PCM task, sửa route/EOF/VAD/OTA. Chưa có trace heap/stack/audio queue của robot để quy toàn bộ lag cho một nguyên nhân. Độ trễ server STT/LLM/TTS, Wi-Fi, clipping, thiếu nguồn hoặc L298N vẫn cần đo.

## Nguồn đã nghiên cứu

- 78/xiaozhi-esp32 MIT: đối chiếu AudioOutputTask/queue/drain, không thay toàn bộ nền VN bằng head upstream.
- IOT-AI-VN/xiaozhi-esp32_vietnam pinned137deb6791a93e4571dc6e183d1c0960ed8b22af: tiếp tục dùng Helix và ESP audio simple decoder hiện có, giữ giấy phép kèm gói.
- ledienbien-ai/ESP32-DBrobot-Xiaozhi: public tree hiện có README/config/license, không có main source để lấy trình phát đã kiểm chứng; không sao chép chức năng chỉ quảng cáo.
- dbotai.pages.dev: trả403 trong môi trường này; không suy ra chức năng/mã nguồn từ trang không đọc được.
- xiaozhi.vn: trang phân phối firmware, không dùng BIN không rõ ánh xạ GPIO/khóa OTA thay mã dự án.
- Espressif esp-adf-libs esp_audio_simple_dec.h: giữ contract consumed/decoded_size/buffer growth. Live VOV được ffprobe xác nhận AAC-LC48k mono; không bật thêm AAC+ tốn tài nguyên khi chưa cần.

## Kiểm chứng và giới hạn

Chạy toàn bộ test kế thừa, fault HTTP/TLS/init/redirect/alloc/header/body/network, sanitizer bộ đệm, GPIO/PWM HAL, button/servo/range, face envelope/UTF8 và test v116 VAD/câu lệnh/ID3. Nguồn mạng thật được thử riêng với FFmpeg host (không phải ESP decoder).

Chưa đo latency/STT accuracy, cuộc thoại dài/nhiều lượt, acoustics, mất Wi-Fi thật, motor, servo, HC, nút vật lý, OTA/rollback/mất điện trên robot. Không tuyên bố đã sửa dứt điểm các hiện tượng phần cứng. Không có bằng chứng phần cứng để tự ý tăng PWM25%/40% hoặc gain MIC.
