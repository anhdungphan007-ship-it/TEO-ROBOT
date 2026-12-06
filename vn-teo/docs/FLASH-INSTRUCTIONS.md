# TÈO AI v1.1.0 — nạp từ native v1.0.0

Chỉ ESP32-S3 N16R8, GPIO đúng bảng của dự án. Chưa kiểm thử trên robot thật.
Tắt nguồn motor riêng, kê bánh khỏi mặt sàn trước khi nạp. Giữ GND chung khi thử.
Không chọn Erase Flash, không xóa NVS. Không dùng file merged.

## Ưu tiên chỉ ghi app

1. Đối chiếu SHA256SUMS.txt và BUILD-REPORT.json của chính Release này.
2. Nếu `partition_identical_to_v1` và `app_only_compatible_from_native_v1` đều true: dùng ESP Tool với chip ESP32-S3, DIO, Flash16MB.
3. Ghi `teo-xiaozhi-vn-1.1.0-app.bin` ở `0x20000` nếu robot đang chạy native v1.0.0 được nạp bằng gói USB gốc, chưa chuyển slot OTA.
4. Nếu chưa biết slot đang được chọn, ghi cùng app vào CẢ `0x20000` và `0x620000` theo APP-ONLY-OFFSETS.json. Không thay otadata; cả hai slot native có cùng bản mới.
5. Không ghi bootloader, partition-table, ota_data_initial hoặc vùng dữ liệu.
6. Nếu báo cáo `assets_identical_to_v1` false: cần ghi thêm `assets.bin` tại offset thực từ FLASH-OFFSETS.json (dự kiến `0xA20000`, phải đối chiếu kết quả build). Khi đó không còn là cập nhật chỉ app. USB ZIP chứa assets khi thực sự cần.

FLASH-OFFSETS.json ghi toàn bộ sản phẩm build để kiểm toán; không phải yêu cầu ghi lại tất cả các mục. USB ZIP chỉ chứa app, tài liệu và assets nếu cần. NVS `0x9000+0x6000`, robot_data `0xC20000+0x3E0000` không được ghi.

## Wi-Fi / AI / OTA

Native namespace Wi-Fi và tài khoản giữ như v1.0.0, không có lệnh xóa NVS. Điều này không chuyển đổi cấu hình từ firmware TEO Dashboard cũ sang namespace native.
Giữ TLS và máy chủ native; AI vẫn cần Internet. Sau khi cấu hình/ghép thiết bị lần đầu, sử dụng hằng ngày không cần điện thoại hoặc BOOT.
Mã native v1.0.0 có HTTP uploader tại `http://IP-ROBOT/ota` (port80): ghi slot app kế tiếp qua esp_ota, kiểm image, chọn boot slot; không ghi partition/NVS. Khi báo cáo build xác nhận partition và assets đều trùng v1.0, có thể dùng đường này để nâng từ v1.0 lên v1.1 bằng đúng app.bin đã kiểm SHA256: tắt nguồn motor, cùng Wi-Fi, mở trang /ota, chọn app.bin, Upload và đợi reboot. Chưa kiểm thử upload trên robot thật. Nếu trang không mở hoặc updater báo lỗi, dùng USB; không nạp ZIP/merged vào /ota.
Sau khi lên v1.1, uploader HTTP generic bị vô hiệu vì chưa có cơ chế kiểm GPIO/nguồn gói; không có Auto OTA GitHub mới. Đây là đường chuyển tiếp từ v1.0, không phải OTA đã được kiểm chứng trên thiết bị.

## Thử trên robot

1. Chưa cấp nguồn motor: xác nhận TFT, tiếng Việt, Wi-Fi, ghép AI, MIC/loa. Bật nguồn không cần BOOT và chờ tự nghe; hỏi câu thường, chờ trả lời rồi tự nghe lại.
2. Cấp nguồn motor, bánh kê cao: xác nhận boot không xuất PWM. Nói “tiến lên”: mặc định 25%, tối đa40%, 200ms; xác minh tự dừng. Thử lùi/trái/phải và “tiến hai giây”.
3. Thử “đi chậm hơn”, “đi nhanh hơn”, “đặt tốc độ 30 phần trăm”. Thay đổi tốc độ áp dụng cho lệnh chạy tiếp theo, không kéo dài lệnh đang chạy.
4. Khi nghe, nói “dừng ngay”; thử STOP giữa lệnh 2giây. Thử ngắt Wi-Fi/phiên AI và xác nhận PWM dừng, không chạy lại khi nối lại.
5. Nói “không tiến lên”, “tiến lên được không”, “hãy nói tiến lên”, câu dài/mơ hồ: không chạy. Câu ngoài ngữ pháp an toàn bị từ chối dù AI hiểu nghĩa. Không biến phần mềm thành chứng cứ đã thử tiếng vọng thực tế.
6. Trong lúc loa phát và 1,5giây sau mỗi khối DAC, firmware không cấp quyền chuyển động mới. Không có AEC hoặc local STOP detector: “dừng ngay” có thể không được nghe lúc loa phát. Dùng công tắc nguồn motor để dừng khẩn; timer vẫn giới hạn3giây. Thử tiếng vọng thực tế trước khi đặt xuống sàn.
7. Kiểm tra TFT không nhấp nháy, khuôn mặt, STT, TTS, footer PWM. Footer cập nhật100ms khi có thay đổi; hội thoại xuống dòng trong vùng56px, câu quá dài có thể bị cắt.

Không có encoder: driver chỉ báo PWM đã xuất, không biết bánh bị kẹt hay đã quay.
Hiệu chỉnh độc lập được đọc từ namespace mới `teo_motor_v11`: `trim_left/right`50–100%, `invert_left/right`0/1. Không sửa namespace native khác. Bản này chưa có giao diện giọng nói ghi các giá trị hiệu chỉnh; muốn thay cần provision NVS có kiểm soát hoặc chỉnh mặc định và build lại.
