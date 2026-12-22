# Nạp TÈO v1.2.5 Testing, giữ cấu hình

1. Tải APP BIN và SHA256SUMS của cùng Release v1.2.5-testing. Giữ file APP của v1.2.2-motorfix.1-testing để quay lại.
2. Ngắt nguồn motor và kê bánh khỏi sàn. Kết nối cổng COM ESP32-S3 với laptop bằng cáp dữ liệu; Chrome mở https://espressif.github.io/esptool-js/ . Laptop vẫn dùng Wi-Fi nhà, không cần chuyển sang AP TÈO.
3. Nếu Console đang mở, Stop/Disconnect trước khi Program Connect cùng COM. Xem Serial115200 lúc boot để biết partition được nạp:0x20000 là ota_0,0x620000 là ota_1. Chọn đúng slot đang chạy; không đoán từ tên file.
4. Add File: teo-xiaozhi-vn-1.2.5-app.bin tại địa chỉ slot đang chạy. Offset được đối chiếu bảng phân vùng thực trong build: ota_0=0x20000, ota_1=0x620000, mỗi slot0x600000. Giữ Flash Mode/Frequency/Size=keep. KHÔNG Erase All/Erase Flash. KHÔNG nạp bootloader, partition, otadata, NVS hay assets.
5. Program, chờ Hash of data verified. Disconnect, nhấn RESET, mở Console115200 kiểm tra version1.2.5. MD5 ghi Flash thành công chỉ chứng minh dữ liệu được ghi, chưa chứng minh phần cứng chạy đúng.
6. Khi chưa rõ slot hoạt động, lấy Serial boot log để xác định; không ghi cả hai slot nếu muốn giữ bản tốt còn lại. File FLASH-OFFSETS.json cung cấp cả hai địa chỉ hợp lệ, không có nghĩa phải ghi cả hai.

Quay lại: nạp APP cũ v1.2.2-motorfix.1 vào cùng slot đang hoạt động, vẫn không xóa Flash/NVS. Bản cũ tại https://github.com/anhdungphan007-ship-it/TEO-ROBOT/releases/tag/teo-xiaozhi-vn-v1.2.2-motorfix.1-testing . Chưa có bằng chứng tự rollback trên thiết bị; đây là phục hồi USB chủ động.

v1.2.5 là Testing/USB-only, không tự cài qua Stable và không thêm OTA mới. HC-SR04 chưa nối hoặc ECHO sai sẽ chặn motor đúng thiết kế. ECHO40 phải qua chia áp, không đưa5V trực tiếp vào GPIO.
