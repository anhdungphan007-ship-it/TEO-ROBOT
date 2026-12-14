# Nghiệm thu v1.2.4 Testing

| Chức năng | Tệp | Kiểm thử host | Build | Cần thử trên robot | Trạng thái / hạn chế |
|---|---|---|---|---|---|
| Nền 1.2.2, GPIO, bảng phân vùng 6 MB, USB-only | profile, package.py | Sao sánh diff | BUILD-REPORT | Xác nhận slot boot trước nạp | Board không có trong CI |
| Bốn motor, lệnh, 40/75/100%, PWM tùy chọn, STOP | teo_motor.cc, teo_motor_policy.h | Parser, HAL, thời hạn, đảo chiều | GitHub Actions | Đo PWM, dòng và lực phanh bốn bánh | Giá trị logic không phải RPM |
| Nút GPIO38, khóa tay, dừng khẩn cấp | teo_motor.cc, teo_full.cc | Engine và debounce | GitHub Actions | Nhấn khi treo UI/media, thử mất mạng | Cần xác nhận latch trên board |
| Servo và HC-SR04 | teo_full.cc, teo_nav_policy.h | Mapping, bound, stale/echo | GitHub Actions | Kiểm tra chạm cơ khí, reboot NVS, rút ECHO | 10–170° cần hiệu chỉnh thực tế |
| AUTO, SCAN, AVOID | teo_motor.cc, teo_nav_policy.h | Lọc mẫu, duty và hành lang | GitHub Actions | Quãng dừng, cặp driver, hướng rẽ, mất echo | Quét cạnh dừng ngắn, tiếp tục khi đo lại giữa. Chưa có điều kiện chạy khi quét cạnh hay vượt vật cản sát đầu |
| TFT, biểu cảm, marquee, cảnh báo | teo_face*, teo_display_policy.h | 18 bảng hình học và ưu tiên trang | GitHub Actions | TFT thật, tiếng Việt, FPS, heap, AFE | Chưa đo flicker; không điều khiển đèn nền |
| Radar, motor, đồng hồ, nhạc và hệ thống | teo_face_ui.inc | Tiêu chí mẫu cũ và ưu tiên | GitHub Actions | Xác nhận góc, text, PCM và NTP | Radar là phép đo sector; trang nhạc chưa có tiến độ đáng tin, đĩa chỉ đổi màu |
| AFE/I2S/Opus và MP3/HLS | prepare.py, teo_full.cc | Bất biến đường HLS và resampler | GitHub Actions | HLS hợp lệ, dừng, trở lại hội thoại | Chưa thử SoundCloud live |
| SRAM và tài nguyên | package.py, TEO_MEMORY | Bố trí mảng, không thêm framebuffer | ELF/MAP, size files | Heap before/after, stack, soak test | SRAM tĩnh không đại diện heap |
