# Tèo AI Phone v0.1.0 — Android companion (experimental)

Ứng dụng dùng điện thoại làm mic/loa cho Tiểu Trí theo giao thức Xiaozhi WebSocket v1. Firmware ESP32 v0.2.0 và Dashboard đang chạy không cần sửa/nạp lại. Hội thoại chạy trên điện thoại, **chưa relay âm thanh qua ESP32 hoặc đồng bộ trạng thái AI vào Dashboard**. Đây là bước thay phần cứng I2S bằng điện thoại, không phải firmware AI hoàn chỉnh trên ESP32.

## Cài và dùng
1. Tải `teo-ai-phone-v0.1.0-arm64.apk` từ Release Private `phone-v0.1.0`, đăng nhập GitHub đúng tài khoản. Hỗ trợ Android >=8.0, ARM64; ưu tiên A35 để thử. Chưa xác minh J7 Prime có OS ARM64. Kiểm tra SHA256SUMS.txt. Cho phép cài APK cho trình duyệt/trình quản lý file khi Android hỏi.
2. Kết nối điện thoại với Wi-Fi nhà **có Internet**; có thể cùng mạng ESP32. Chưa cần gắn mic/loa vào ESP32. Đừng dùng AP ESP32 không có Internet để thử AI.
3. Mở Tèo AI Phone. Cấu hình OTA URL HTTPS; mặc định tham khảo upstream là `https://api.tenclass.net/xiaozhi/ota/`. Bấm **Lấy cấu hình / mã ghép**. Ứng dụng gửi ID ngẫu nhiên dạng MAC locally-administered, client UUID và mô tả `android-virtual`, không giả MAC thực của ESP32.
4. Nếu máy chủ trả mã ghép: dùng tài khoản quản lý Tiểu Trí tương ứng nhập mã, quay lại bấm lấy cấu hình lần nữa. App không tạo tài khoản, không chấp nhận điều khoản/đăng ký trả phí hộ. Máy chủ có thể không chấp nhận Android virtual hoặc yêu cầu activation HMAC phần cứng; app chưa hỗ trợ HMAC đó. Khi ấy cần máy chủ hỗ trợ client ảo và URL WSS/token cấp hợp lệ. Không khẳng định endpoint mặc định luôn cấp quyền hoặc miễn phí.
5. Có thể nhập URL **WSS** và token AI của máy chủ riêng, rồi bấm **Kết nối Tiểu Trí**. **Token AI khác token Dashboard ESP32**; không dán token Dashboard vào ô AI. Không chấp nhận TLS self-signed hoặc WS/HTTP cleartext cho đường AI.
6. Sau hello thành công, bấm **Nói**, cấp quyền mic, nói rồi bấm **Gửi câu nói / Dừng thu**. Tối đa 30 giây/lượt. Audio Opus mono 16 kHz, 60 ms/frame gửi qua Wi-Fi/Internet đến máy chủ đã chọn. Nhận Opus và phát loa điện thoại theo sample rate server (8/12/16/24/48 kHz). Giọng/ngôn ngữ AI tùy agent trên server.
7. Không muốn dùng mic: nhập chữ và bấm Gửi chữ cho AI. Dùng message listen/detect theo giao thức upstream; không phải model AI giả. Có nút dừng mic/loa và ngắt kết nối.
8. Ra nền/khóa màn hình/chuyển sang trình duyệt: app ngắt mic/loa/WebSocket, không tự thu lại. Quay lại bấm Kết nối. Chưa nghe nền, chưa wake word “Tèo ơi”; có thể nói cụm từ đó trong lượt bấm Nói nhưng không phải kích hoạt độc lập.
9. Mở Dashboard bằng trình duyệt: dùng IP LAN ESP32 trên Wi-Fi nhà hoặc 192.168.4.1 khi kết nối AP. Đăng nhập Dashboard như cũ; app không đọc/lưu token Dashboard. Chuyển trình duyệt tạm dừng AI. Mọi lệnh MCP/IoT máy chủ gửi bị bỏ qua; không chạy motor.

## Bảo mật và giới hạn
Cấu hình/token AI lưu AES-GCM bằng Android Keystore; allowBackup=false; không lưu lịch sử/audio vào file, không log token hoặc raw response. Dữ liệu hội thoại/audio vẫn gửi tới máy chủ người dùng chọn; tùy chính sách của nhà cung cấp. Không có API key mặc định hoặc tài khoản nhúng. Mic chỉ bật khi bấm Nói, không tự khởi động. TLS hostname/certificate được kiểm tra mặc định. Hàng đợi audio/outbound giới hạn; nghẽn thì ngắt, không tự bật lại mic. Không cam kết AEC/barge-in hoàn hảo; push-to-talk ưu tiên để tránh loa lọt mic.

Libopus 1.5.2 ghim commit ddbe48383984d56acd9e1ab6a090c54ca6b735a6 (BSD), license kèm Release. OkHttp 4.12.0 (Apache-2.0). Không nâng/thay ứng dụng EMR/Voice Trigger, không dùng ASUS runner. APK ký bằng key riêng; chỉ backup mã hóa được đăng Release, không chứa key plaintext. Giữ secret OTA hiện có để khôi phục key ký APK; đổi/xóa secret sẽ làm restore thất bại và workflow dừng, không tự đổi danh tính ký.

## Kiểm thử phải phân biệt
- JUnit: hello/Opus parameters, start/stop/detect text escaping, sample-rate/transport checks, refuse insecure URL/embedded credentials/fragments.
- Build Android + kiểm tra chữ ký APK: xem Actions và BUILD-REPORT.txt; chỉ xác nhận sau job thành công.
- Cần người dùng thử A35: cài APK, ghép tài khoản/server, quyền mic, STT, câu trả lời TTS, âm lượng, dừng/ra nền/mất mạng, reconnect, nhập chữ.
- **Chưa kiểm thử live account activation, hội thoại thật, microphone/speaker trên Android hoặc firmware bridge ESP32.** Nếu server yêu cầu chứng thực phần cứng, chưa đáp ứng; không báo thành công giả.

Nguồn giao thức:
- https://github.com/78/xiaozhi-esp32/blob/main/docs/websocket.md
- https://github.com/Xiaozhi-AI-IoT-Vietnam/xiaozhi-esp32_vietnam (main/protocols/websocket_protocol.cc, main/ota.cc)
- https://github.com/xiph/opus/tree/ddbe48383984d56acd9e1ab6a090c54ca6b735a6
