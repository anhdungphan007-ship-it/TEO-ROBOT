# Nạp TÈO — Xiaozhi Việt Nam 1.0.0

Bản thử nghiệm được tùy chỉnh từ IOT-AI-VN/xiaozhi-esp32_vietnam, commit 137deb6791a93e4571dc6e183d1c0960ed8b22af. ESP32-S3 N16R8 duy nhất. Kiểm thử build không thay thế thử phần cứng.

## Nạp USB bằng Chrome, giữ dữ liệu
1. Tải và giải nén teo-xiaozhi-vn-1.0.0-usb.zip. Ngắt nguồn motor, giữ nguồn ESP32 ổn định.
2. Mở https://espressif.github.io/esptool-js/ . Cắm cổng USB-UART/COM của ESP32, chọn Connect. Nếu không vào download: giữ BOOT, bấm rồi thả RESET, sau đó thả BOOT.
3. Thêm đủ 5 file bên dưới. Offset được CI đối chiếu trực tiếp flasher_args.json và partition-table.bin, kiểm tra SHA256 trong SHA256SUMS.txt.

| Flash Address | File |
|---|---|
| 0x0 | bootloader.bin |
| 0x8000 | partition-table.bin |
| 0xF000 | ota_data_initial.bin |
| 0x20000 | teo-xiaozhi-vn-1.0.0-app.bin |
| 0xA20000 | assets.bin |

4. Flash Mode/Frequency/Size chọn **keep**. Không tick Erase all, không bấm Erase Flash. Bấm Program, đợi toàn bộ 5 file hash verified.
5. Disconnect, bấm RESET không giữ BOOT. Nếu cần đọc log: Console 115200.

Đây là chuyển sang firmware Xiaozhi native, cần bảng phân vùng và assets mới, KHÔNG dùng OTA có chữ ký của Dashboard TÈO cũ. Không nạp riêng app lên bảng phân vùng TÈO cũ. Không nạp file full/merged vào 0x0 nếu muốn giữ dữ liệu.

NVS 0x9000–0xEFFF và robot_data 0xC20000–0xFFFFFF được giữ nguyên, không file nào ghi vào hai vùng đó. Hai slot app mới 4MB tại 0x20000 và 0x620000; assets 2MB tại 0xA20000. Dữ liệu cũ còn trên flash nhưng firmware native dùng namespace cấu hình khác nên có thể phải cấu hình Wi-Fi/ghép thiết bị lại. Không có công cụ motor/Dashboard/bản đồ/lịch cũ trong bản giọng nói này.

## Dây không thay đổi
| Thiết bị | Chân | GPIO |
|---|---|---|
| INMP441 | SCK/BCLK | 17 |
| INMP441 | WS | 15 |
| INMP441 | SD | 16 |
| INMP441 | L/R | GND |
| INMP441 | VDD | 3V3 |
| PCM5102A | BCK | 13 |
| PCM5102A | LRCK/LCK | 18 |
| PCM5102A | DIN | 8 |
| PCM5102A | SCK/MCLK | GND |
| TFT ST7735 128x160 | SCK | 12 |
| TFT | SDA/MOSI | 11 |
| TFT | A0/DC | 10 |
| TFT | RESET | 9 |
| TFT | CS | 14 |
| TFT | VCC, LED | 3V3 |
| Motor trái | INT1+INT3 / INT2+INT4 | 4 / 5, giữ LOW |
| Motor phải | INT1+INT3 / INT2+INT4 | 6 / 7, giữ LOW |

Tất cả GND chung. PCM5102A là DAC ngõ ra line-level: nối L/GND hoặc R/GND vào loa có ampli/jack AUX, không nối loa thụ động trực tiếp. Nguồn module DAC phải đúng thông số board của bạn. Không có loa vẫn xem chữ TFT; không đánh giá âm thanh chỉ từ log I2S.

## Dùng thử
- Chờ TFT khởi động. Nếu Wi-Fi cũ không được native nhận, kết nối AP được hiển thị trên TFT để cấu hình Wi-Fi nhà; quay về Wi-Fi nhà sau đó.
- Máy chủ mặc định https://api.tenclass.net/xiaozhi/ota/ cho tài khoản Xiaozhi hiện tại. Nếu hiện mã kích hoạt, ghép tại https://xiaozhi.me/ bằng tài khoản của bạn. Không nhập token Dashboard TÈO vào token Xiaozhi.
- Sau khi online, bấm BOOT một lần để vào hội thoại và nói bằng MIC trên xe. Nói xong ngừng để VAD gửi, câu trả lời thật hiển thị trên TFT/phát qua DAC. Không chờ ghi đủ 5 giây như luồng thử TÈO cũ.
- Model wake word native là “Ni hao Xiao zhi”, chưa phải “Tèo ơi”. Bấm BOOT là cách kiểm tra chắc chắn; bấm 5 lần là reset cấu hình Wi-Fi, tránh bấm liên tiếp nhầm.
- Kiểm tra chữ “Tèo, tiếng Việt, chào bạn”, màu/chiều TFT và tiếng MIC/loa thực tế. Nếu lệch hình/màu hoặc không kết nối, gửi phần log khởi động và lỗi; che thông tin xác thực.
- Cập nhật tự động firmware generic của máy chủ bị chặn để không tự đổi GPIO. Chỉ dùng bản cập nhật build riêng đúng profile/phân vùng này. Không có Auto OTA GitHub cũ trong firmware native này.
- Muốn trở về TÈO: dùng bộ nạp sparse TÈO đúng phiên bản (bootloader/partition/otadata/app), không xóa NVS. Không trộn partition của hai firmware.
