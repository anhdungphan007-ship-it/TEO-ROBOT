# Virtual Hardware Lab v0.2.0 — experimental preview

## Dùng bằng Android
- Nạp `teo-robot-v0.2.0-merged.bin` tại `0x0` bằng công cụ hỗ trợ ESP32-S3. Chưa kiểm thử Lyli + OTG/cổng USB cụ thể. Chưa nối motor khi nạp.
- Lấy SSID/AP password/token từ USB-UART console 115200 như v0.1.0. **Chưa kiểm chứng cách lấy token hoàn toàn bằng điện thoại**; nếu Lyli không đọc được serial, đây là bước chặn provisioning cần giải quyết tiếp. Không có mật khẩu/token mặc định.
- Kết nối AP TEO-ROBOT-xxxxxx, mở http://192.168.4.1, nhập token, chọn **Virtual Hardware Lab**. Hoặc dùng IP LAN sau cấu hình Wi-Fi.
- Lệnh chạy tối đa 1,5 giây, không tự duy trì. PWM -100..100 theo FL/FR/RL/RR. Thử gain 0..2 cho từng motor để mô phỏng lệch tốc độ.
- Khoảng cách dưới 20 cm, mất vạch hoặc pin dưới 10% dừng mô phỏng. Khôi phục cảm biến không tự chạy lại. Emergency chốt đến khi bấm gỡ; gỡ vẫn đứng yên. Reboot/chuyển cấu hình luôn dừng.
- OTA: chờ 60 giây sau boot; dừng; dùng OTA .bin + manifest.json cùng Release, không dùng merged. Giữ khóa và schema NVS cũ.

## Chế độ và phần cứng
Simulation dùng dữ liệu ảo cho mọi thiết bị bật, không phát GPIO. Hybrid chọn thật/ảo từng thiết bị; chọn thật báo unavailable, không âm thầm giả số đọc. Hardware chọn tất cả thật và khóa chuyển động vì chưa có adapter thật.

**Không có adapter ngoại vi thật trong preview này.** Chưa có sơ đồ board/driver được xác minh nên GPIO chỉ là cấu hình dự kiến, không tạo tín hiệu. Mục tiêu Hardware/Hybrid với ngoại vi thật chưa hoàn tất.

17 mục cấu hình: mic, MAX98357A, TFT, 4 motor, 2 L298N Mini, 2 TCRT5000, MPU6050, encoder, HC-SR04, servo, nguồn, Yoosee. Mỗi mục 8 ô GPIO, -1 = chưa gán; chưa quy định role khi chưa có driver. Chặn trùng chân trong thiết bị bật và chân reserved. Whitelist bảo thủ: 1..18,21,38..42,47..48; chặn USB/UART/flash/PSRAM/strapping/chân không hỗ trợ. Chưa hỗ trợ chia sẻ bus I2C/I2S trong validator; whitelist không xác nhận routing PCB thực.

## Mức mô phỏng
- Robot 3 tầng, 4 bánh, khung 10 × 20 cm: minh họa CSS, không mô phỏng vật lý 3D.
- PWM, chiều quay, tốc độ chuẩn hóa và gain từng bánh; encoder tính từ tốc độ ảo. Chưa nhập xung encoder riêng từng kênh.
- TCRT5000 dùng một tín hiệu mất vạch tổng hợp, chưa mô phỏng độc lập 6 kênh hay thuật toán bám ron thực.
- HC-SR04 nhập khoảng cách, MPU6050 nhập yaw cộng mô hình quay đơn giản, pin nhập phần trăm; không mô phỏng sụt áp/dòng tải.
- Servo/mic/loa/driver/Yoosee chỉ có trạng thái backend/GPIO, chưa mô phỏng giao thức, chuyển động servo hay video.
- TFT ảo có biểu cảm bình thường/vật cản/emergency, không giả lập controller LCD cụ thể.
- RAM/PSRAM/Flash/Wi-Fi/uptime đọc runtime thật. AI luôn báo chưa tích hợp. Log polling 800 ms; 80 sự kiện RAM, mất sau reboot.

## Âm thanh và AI
v0.1.0 chỉ tham chiếu nguồn Tiểu Trí, chưa liên kết ứng dụng hội thoại. Giữ upstream và commit/khóa cũ, **không tuyên bố có AI hội thoại**. Nhập văn bản là kênh thử Lab, không gửi AI và không tạo lệnh motor.

HTTP IP LAN không là secure context. getUserMedia cần secure context và quyền microphone. Chưa triển khai HTTPS/certificate provisioning, PCM/Opus WebSocket, jitter buffer hoặc bridge Xiaozhi, vì thế **chưa có âm thanh hai chiều qua Wi-Fi**. Không hướng dẫn tắt bảo vệ Chrome. HTTPS gọi HTTP LAN còn có mixed-content/Local Network Access.

Nút nhận giọng nói chỉ khả dụng khi secure context và SpeechRecognition API có mặt; người dùng bấm một lượt, vi-VN. Dịch vụ trình duyệt có thể gửi audio lên mạng; không phải wake word offline. Khớp chữ “Tèo ơi” chỉ là kiểm tra transcript, chưa thử Chrome Android. Trên HTTP dùng nhập văn bản hoặc bàn phím giọng nói Android. Loa thử bằng SpeechSynthesis trên điện thoại, không phải audio AI từ ESP32; sự kiện onend chưa chứng minh người dùng nghe được.

Nguồn: https://developer.mozilla.org/en-US/docs/Web/API/MediaDevices/getUserMedia ; https://developer.mozilla.org/en-US/docs/Web/API/SpeechRecognition ; https://developer.mozilla.org/en-US/docs/Web/Security/Defenses/Local_network_access

## Kiểm chứng và giới hạn
Host C++: boot stop, command timeout, emergency latch/reset, obstacle/line/battery, gain từng bánh, Hybrid/Hardware fail-closed, GPIO reserved/conflict, NaN và PWM sai. Giữ test A*/scheduler/khóa chuyển động cũ. Static: partition 16 MB, hai slot bằng nhau, không GPIO output, JS syntax. Build/size/chữ ký/hash chỉ xác nhận khi Actions thành công, xem BUILD-REPORT.txt/firmware-size.txt cùng Release.

Chưa thử: board thật, Lyli OTG, Chrome Android/mic/loa, Wi-Fi/NVS/OTA/rollback/watchdog trên mạch, mọi ngoại vi thật, chạy lâu/pin/nhiệt. Hai slot OTA giữ 6 MiB, packaging từ chối app vượt slot. Dashboard không giả số đo 16 MB/8 MB, chỉ hiện runtime.

## Bảo mật và an toàn
API yêu cầu token, không lưu localStorage/không CORS/CDN. HTTP LAN chưa mã hóa token; không mở Internet. Không nhúng PAT hoặc private signing key. Lưu config sau validate, không lưu lệnh chạy/sensor giả. Lease 1,5 giây, tick 50 ms. pagehide/blur/hidden gửi stop best-effort; timeout vẫn độc lập khi mất trang. Emergency RAM, reboot luôn dừng. Watchdog 15 giây giữ nguyên. Không GPIO output nên chưa chứng nhận cơ chế cắt motor thật.
