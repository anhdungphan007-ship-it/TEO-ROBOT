# TÈO Xiaozhi Việt Nam v1.1.6

Kế thừa v1.1.5 a9d166315525daab0e34d051eb81cc5f3c493bf4. Không đổi GPIO, bảng6MB, bootloader, khóa RSA, Wi-Fi/Xiaozhi hoặc NVS người dùng.

- Sửa URL MP3 bị gửi nhầm sang AAC; dùng lại Helix MP3 của upstream, ESP AAC của radio, cùng resampler/I2S hiện tại.
- Loại bỏ tác vụ FFT cũ cạnh tranh với khuôn mặt: không còn chép PCM vào buffer FFT không kiểm tra dung lượng hoặc force-delete task FFT. Giữ khuôn mặt/mắt/miệng theo PCM và dòng chữ chạy.
- Chuyển thông báo PCM đầu tiên ra khỏi tác vụ I2S. Giới hạn chờ producer âm thanh250ms, log thiếu dữ liệu/heap/stack; giữ jitter360ms/max500ms của v1.1.3 đến khi đo thực tế.
- MP3: bỏ ID3 xuyên chunk ở luồng tải, giữ phần MP3 cuối sau EOF, từ chối overflow thay vì bỏ byte im lặng. Archive: đọc metadata/files riêng để tránh tải trường thừa vượt64KB.
- VAD thực được làm mới khi MIC vẫn đang có tiếng sau cooldown; không cấp lại lệnh motor đã tiêu thụ. Giữ PWM25% mặc định/cap40%, ramp và deadtime150ms,200ms mặc định/max3s. Thêm các câu lệnh tiếng Anh đóng; không tự tăng công suất.
- OTA: “Tèo, cập nhật phần mềm đi” dừng motor/media, chờ90s sau boot/idle/tài nguyên/nguồn, tự kiểm tra và cài Stable mới hợp lệ. Không phụ thuộc grant VAD của motor; vẫn yêu cầu phiên STT hợp lệ và cooldown chống tiếng loa. Nguồn UPS xác nhận một lần, không phải đo điện áp. Không cần bật Auto OTA cho mỗi yêu cầu thủ công. Kiểm tra30phút khi Auto OTA bật.
- Lưu kết quả phiên bản OTA để hiển thị sau self-test; lỗi ghi NVS OTA không abort. HTTPS/RSA/SHA256/size/layout/boot hash/rollback giữ nguyên.

Các test host/HAL và nguồn mạng được ghi trong BUILD-REPORT/STABILITY-REPORT. Nguồn VOV1/2/3 và MP3 Archive trả HTTP200, FFmpeg host giải mã ra PCM; điều đó KHÔNG chứng minh bộ giải mã ESP32 hoặc loa thật đã chạy tốt. Chưa kiểm thử hội thoại dài, âm thanh, chuyển động hoặc OTA/rollback trên robot.

Không có AEC/wake word offline, nguồn nhạc mới hay tự lái. Bản này vẫn cần nhấn GPIO38 khi nhạc đang phát để nghe lệnh tin cậy. Tìm nhạc chỉ nguồn public-domain có MP3; không hứa tìm được mọi bài thương mại. Internet/máy chủ có thể gây chậm độc lập firmware. Giữ các Release cũ.
