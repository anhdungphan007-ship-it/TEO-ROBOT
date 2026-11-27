# TÈO Virtual Hardware Lab — v0.2.0 preview

Hướng dẫn mới và giới hạn chính xác: [docs/VIRTUAL-LAB.md](docs/VIRTUAL-LAB.md).

Bản này bổ sung Lab mô phỏng, cấu hình ba chế độ và chốt dừng khẩn cấp. **Chưa có adapter ngoại vi thật, chưa có hội thoại Tiểu Trí trong binary, chưa truyền âm thanh hai chiều; chưa kiểm thử Android/Lyli/board thật.** Giữ nền Wi-Fi, NVS, lịch, bản đồ và OTA của v0.1.0 bên dưới. Tệp/phần mô tả v0.1.0 bên dưới là tài liệu nền lịch sử; tải tệp v0.2.0 từ Release mới cho Lab.

---

# TÈO AI ROBOT — v0.1.0

Firmware nền **ESP32-S3 N16R8 (Flash 16 MB, PSRAM Octal 8 MB)**, board 44 chân hai cổng USB-C. Chỉ một cấu hình headless; không gán GPIO ngoại vi. **Chưa kiểm thử trên phần cứng.** Bản phát hành đầu tiên là prerelease dù biên dịch thành công.

## Nguồn nền tảng và công cụ

- Xiaozhi Việt Nam: https://github.com/Xiaozhi-AI-IoT-Vietnam/xiaozhi-esp32_vietnam
- Ghim commit `26cc26bef88b69f29277ed7413aa5d356e3c7623`, nhánh `develop_vn`, phiên bản nguồn `2.0.5.06`, giấy phép MIT giữ nguyên trong LICENSE.
- Toàn bộ nguồn gốc được tham chiếu bằng git submodule `upstream/xiaozhi-vietnam`. Lớp Settings NVS `main/settings.*` được tái sử dụng nguyên bản, dùng lưu Wi-Fi.
- Nguồn gốc yêu cầu ESP-IDF >=5.4; workflow upstream dùng nhánh 5.5. Bản nền headless này ghim **ESP-IDF v5.4.2**, image `espressif/idf:v5.4.2`.
- Chưa liên kết phần ứng dụng hội thoại upstream vào binary headless: nguồn này khởi tạo audio/display, kéo nhiều thư viện LCD, LVGL, codec, camera, ESP-SR và tài nguyên chưa cần thiết. Giữ nguyên upstream để tích hợp trở lại khi xác định mic/loa/LCD và GPIO, không viết lại stack hội thoại.
- Bản nền chỉ dùng component chuẩn ESP-IDF và cJSON/mbedTLS đi kèm; không tải toàn bộ dependency upstream. Câu “Tèo ơi” **chưa nhận diện**. Không chạy camera, mic, loa, màn hình hoặc motor.

## Chức năng

| Hạng mục | v0.1.0 |
|---|---|
| Wi-Fi STA + AP WPA2 quản trị, cấu hình bằng Web trên điện thoại | Đã viết; cần kiểm thử trên mạch |
| NVS lưu Wi-Fi, token, lịch nhắc, bản đồ | Đã viết; không tự xóa khi lỗi |
| NTP, múi giờ Việt Nam UTC+7 | Đã viết; cần Internet để xác lập giờ sau mất điện |
| Dashboard tiếng Việt, giao diện điện thoại Glass | Đã viết; không cần CDN/Internet |
| Uptime, phiên bản, IDF, RAM/PSRAM/Flash thực tế | Đã viết; không giả số đo 8/16 MB |
| Nhật ký | 80 sự kiện RAM; mất khi reboot; không lưu mật khẩu vào Web log |
| Task watchdog | Main task và idle watchdog; timeout 15 giây |
| OTA upload có RSA-2048/SHA256, kiểm tra board/size/app | Đã viết; cần khóa ký Actions và thử nghiệm phần cứng |
| Rollback | ESP-IDF bootloader, xác nhận sau 60 giây khi dịch vụ nền và NVS đạt |
| LED | Chưa gán GPIO do chưa có sơ đồ board chính xác |
| Lệnh di chuyển | Mô phỏng, tự dừng sau 2 giây, không có GPIO motor |
| Bản đồ | Nhập/lưu JSON; A* kiểm thử trên host; chưa định vị thật |
| Scheduler | Tối đa 8 lịch; giờ/ngày; nhắc lại một lần sau 5 phút; xác nhận trên Web |
| Phát nhắc bằng loa, đi đến phòng | Chưa triển khai, chỉ ghi nhật ký khi đến lịch |
| Radar LiDAR | Hiển thị chưa kết nối; không tạo điểm giả |
| AI hội thoại, wake word, sensor fusion | Chờ phần cứng và giai đoạn tích hợp |

## Nạp lần đầu qua USB

1. Tải `teo-robot-v0.1.0-merged.bin` từ Releases Private khi đăng nhập đúng tài khoản GitHub. Kiểm tra SHA256 theo `SHA256SUMS.txt`.
2. Cần thiết bị **USB host** và công cụ flashing hỗ trợ ESP32-S3. Trên máy tính có thể dùng công cụ web Espressif https://espressif.github.io/esptool-js/ với trình duyệt hỗ trợ Web Serial, hoặc `esptool`. **Không khẳng định Chrome Android hỗ trợ Web Serial**; điện thoại cần giải pháp USB OTG/flasher tương thích được kiểm chứng sau.
3. Chọn ESP32-S3, file merged, địa chỉ **0x0**. Chỉ nạp khi cấp nguồn ổn định và chưa nối motor. Nếu không vào download mode tự động, giữ BOOT, nhấn/thả RESET rồi thả BOOT.
4. Hai cổng USB-C có thể là native USB và USB-UART, phụ thuộc board. Chưa xác định cổng/chip cầu USB cụ thể từ mô tả N16R8; không suy đoán. Dùng cổng được công cụ nhận đúng ESP32-S3; có thể cần driver USB-UART của board.
5. Mở USB-UART serial 115200 để đọc tên AP `TEO-ROBOT-xxxxxx`, mật khẩu WPA2 riêng và token Dashboard. Thông tin này không được trả về API Web. Firmware mặc định console UART; native USB serial chưa cấu hình khi chưa xác nhận sơ đồ board.
6. Firmware không bật Secure Boot eFuse/flash encryption. Nạp USB được phép thay thế firmware; chữ ký OTA bảo vệ luồng cập nhật qua Dashboard.

## Cấu hình Wi-Fi bằng điện thoại

- Kết nối AP TEO-ROBOT bằng mật khẩu riêng từ serial; chọn giữ kết nối dù điện thoại báo không có Internet.
- Mở **http://192.168.4.1**, nhập token quản trị. Vào Wi-Fi, nhập SSID và mật khẩu nhà, lưu.
- AP vẫn hoạt động để sửa cấu hình sai; Dashboard cũng truy cập được bằng IP LAN trong Tổng quan.
- Web HTTP chỉ dành mạng nội bộ tin cậy, được bảo vệ thêm bằng token và AP WPA2. Không mở cổng ra Internet. Token không lưu vào trình duyệt sau đăng xuất/tải lại trang. Mạng LAN không được mã hóa HTTP nên người quản trị mạng có thể quan sát token; HTTPS provisioning là cải tiến tương lai.
- Cấu hình không mất khi cập nhật OTA. Nạp merged lại có thể ghi lại boot/OTA metadata; không dùng merged để cập nhật thông thường.

## Cập nhật OTA từ repository Private

1. Đăng nhập GitHub bằng tài khoản có quyền repo; tải **OTA .bin** và **manifest.json** cùng Release. Không cần PAT trong ESP32.
2. Dừng robot/mô phỏng, chờ ít nhất 60 giây sau khởi động. Dashboard → Cập nhật firmware → chọn manifest, kiểm tra phiên bản và thay đổi → chọn OTA .bin → Xác minh và cập nhật.
3. Thiết bị xác minh chữ ký RSA-2048 PKCS#1 v1.5 trên chuỗi UTF-8 `board|version|size|sha256` với SHA256; xác minh chip S3, project `teo-robot-n16r8`, version khớp manifest, dung lượng vừa slot; SHA256 được tính khi nhận dữ liệu. Upload thiếu/sai bị hủy, không đổi phân vùng boot.
4. Bản đồ/lịch/token nằm vùng dữ liệu riêng. Sau ghi thành công, thiết bị reboot và xác nhận bản mới khi NVS cùng dịch vụ nền hoạt động 60 giây. Panic/watchdog trong giai đoạn pending sẽ kích hoạt rollback ở lần boot sau.
5. Rollback **không** tự phát hiện mọi lỗi sau khi đã đánh dấu valid; chưa thử mất điện/thao tác OTA trên mạch. Cho phép nạp lại phiên bản cũ có chữ ký để phục hồi; chưa có anti-rollback eFuse.
6. Kiểm tra bản mới bằng file manifest tải thủ công từ Releases; **chưa tự polling GitHub Private**. Không nhúng PAT. Khóa riêng chỉ ở Actions secret `TEO_OTA_SIGNING_KEY`, khóa công khai ở `main/ota_public.pem`. Không thay khóa tùy tiện vì thiết bị cũ sẽ từ chối chữ ký mới.

## Sơ đồ Flash 16 MB

| Vùng | Offset | Kích thước |
|---|---:|---:|
| NVS Wi-Fi | 0x9000 | 0x6000 (24 KiB) |
| OTA metadata | 0xF000 | 0x2000 (8 KiB) |
| PHY | 0x11000 | 0x1000 (4 KiB) |
| OTA 0 | 0x20000 | 0x600000 (6 MiB) |
| OTA 1 | 0x620000 | 0x600000 (6 MiB) |
| Robot data NVS | 0xC20000 | 0x3E0000 (3,968 KiB) |

Bootloader ở 0x0, partition table ở 0x8000. JSON bản đồ tối đa 180 KB, lưới ≤256×256. Xem `BUILD-REPORT.txt` và `firmware-size.txt` trong Release để biết dung lượng app thực sau build. Flash/PSRAM thực tế chỉ xác minh sau nạp.

## Lịch nhắc

Nhập mảng JSON trong Dashboard, ví dụ:

```json
[{"enabled":true,"minute":1140,"days":127,"text":"Dona ơi, đến giờ học bài","room":"E"}]
```

19:00 theo giờ Việt Nam sẽ ghi sự kiện nhắc; 19:05 nhắc lại nếu chưa xác nhận. `room` chỉ là metadata, chưa kích hoạt di chuyển. Nhấn “Đã nghe nhắc” để hủy nhắc lại đang chờ. Không chạy lịch khi epoch chưa hợp lệ. Sau mất điện cần NTP; RTC sẽ bổ sung khi có linh kiện. Giờ lịch và lịch còn giữ; trạng thái nhắc đang chờ trong RAM không giữ sau mất điện. Sau khi reboot trong cùng phút có thể nhắc lại một lần.

## Kiểm thử

- `g++ -std=c++17 -Wall -Wextra -Werror -I components/robot/include components/robot/robot.cpp tests/robot_test.cpp -o /tmp/teo-test && /tmp/teo-test`
- `python scripts/check.py`: sơ đồ Flash, slot OTA, không GPIO motor và cú pháp JS Dashboard.
- Build chính thức chỉ `workflow_dispatch`, Ubuntu 24.04, IDF 5.4.2; không matrix, không Artifacts, không cache Actions do hạn mức storage gần đầy. Tận dụng image IDF có toolchain sẵn. Timeout 20 phút; không tự retry vô hạn.
- Build thành công không thay cho kiểm thử Wi-Fi/NVS/OTA/rollback/phần cứng. Cần thực hiện checklist trong `docs/HARDWARE-TEST.md`.

