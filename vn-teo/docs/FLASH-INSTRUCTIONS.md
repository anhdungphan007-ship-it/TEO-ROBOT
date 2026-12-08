# Cập nhật v1.1.4 → v1.1.5 bằng Wi-Fi (ưu tiên)

Không cần nạp USB khi robot đang chạy v1.1.4 với bảng6MB và bootloader đã được client xác nhận.

1. Giữ Wi-Fi gia đình có Internet và UPS ổn định. Dừng motor, nhạc/radio và kiểm thử; không đang di chuyển. Không ngắt nguồn khi đang ghi firmware.
2. Nếu chưa xác nhận UPS cho OTA: nói “UPS duy trì nguồn ổn định cho cập nhật” khi điều này đúng. Đây là xác nhận của chủ thiết bị, **không phải phép đo điện áp**. Hoặc nói “Xác nhận nguồn ổn định” cho phiên120giây.
3. Nói “Tèo ơi, kiểm tra bản cập nhật”. Client sẽ kiểm tra GitHub Stable, tự cài khi đủ điều kiện, hiển thị tiến trình và khởi động lại. Auto install mặc định bật trong client; nếu trước đây đã tắt, yêu cầu “Bật tự động cập nhật firmware”. Kiểm tra định kỳ sau boot>=90giây và mỗi30phút vẫn giữ nguyên.
4. Chờ TFT hiển thị v1.1.5, theo dõi hoạt động và chẩn đoán. Không gọi là cập nhật thành công chỉ từ lời AI nói “đã gửi yêu cầu”; xem phiên bản sau reboot.

Manifest/RSA/SHA256/size/hardware marker/bảng6MB/bootloader/nguồn phải hợp lệ. Khi không đủ điều kiện, firmware hoãn và báo lý do; không bỏ qua kiểm tra hoặc tự đổi bootloader/bảng. RSA dùng khóa cũ; không cần PAT.

OTA-COMPATIBILITY.json xác nhận manifest thật được predicate v1.1.4 chấp nhận ở phần mềm. Chưa kiểm chứng OTA/rollback trên robot thật. Rollback cần slot cũ tốt và bootloader hỗ trợ. NVS/Wi-Fi/Xiaozhi được giữ nguyên. Không có ghi assets0xA20000.

## USB dự phòng chỉ khi thiết bị không khởi động hoặc OTA bị chặn có nguyên nhân đã xác định

Mở https://espressif.github.io/esptool-js/ bằng Chrome, nối cổng COM ESP32-S3. Không Erase All/Erase Flash. Dùng APP BIN đúng Release. Nếu không biết slot đang được chọn, có thể ghi cùng APP tại0x20000 và0x620000 theo FLASH-OFFSETS.json; cách này thay cả hai APP nên không còn bản cũ trong slot kia để rollback ngay sau USB. Không nạp bootloader, table, otadata hoặc assets; không ghi0x9000 và0xC20000. Đây là phương án phục hồi, không phải yêu cầu cho OTA tương thích.
