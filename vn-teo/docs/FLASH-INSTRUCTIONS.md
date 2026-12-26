# Nạp APP TÈO v2.0.1 Testing
ESP32-S3 N16R8, DIO, 16 MB Flash. Tải APP BIN và SHA256SUMS.txt từ Release Testing, kiểm tra SHA256 trước nạp. Sao lưu Flash nếu có thể.
1. Ngắt nguồn motor, giữ nguồn USB ESP32, mở công cụ nạp Serial.
2. Xác định chính xác slot đang chạy trước khi ghi: ota_0 = 0x20000; ota_1 = 0x620000. Chỉ ghi APP vào slot đang chạy, không ghi cả hai hoặc tự chọn nếu chưa xác định.
3. Chọn BIN teo-xiaozhi-vn-2.0.1-app.bin, địa chỉ đúng slot. Không Erase Flash, không ghi bootloader/partition/NVS/otadata.
4. Reset, xác nhận Serial báo 2.0.1, thử TEO_MOTOR_STATUS, TEO_SENSOR_STATUS, TEO_AUTO_STATUS, TEO_RAM_STATUS, TEO_MOTOR_STOP.
5. Trên Chrome cùng Wi-Fi mở http://IP-cua-robot:8080, mã ghép nối 8 chữ số trên Serial/TFT. Kiểm tra thả nút, mất Wi-Fi, STOP và E-stop trước thử trên sàn.
