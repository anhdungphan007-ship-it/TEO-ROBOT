# Nạp TÈO v1.1.4, bảo toàn cấu hình

Dành riêng ESP32-S3 N16R8, phân vùng hiện có ota_0=0x20000/6MB, ota_1=0x620000/6MB, robot_data=0xC20000. Không dùng cho bảng4MB/assets riêng.

1. Tắt nguồn motor, giữ nguồn ESP ổn định. Mở https://espressif.github.io/esptool-js/ bằng Chrome, kết nối cổng USB COM của ESP.
2. Tải APP BIN và SHA256SUMS cùng Release. **Không chọn Erase all / Erase Flash.**
3. Để giữ bootloader/bảng/NVS/otadata, chỉ nạp APP. Nếu chưa biết slot đang được chọn, thêm **cùng một APP BIN ở cả0x20000 và0x620000**. Offset được kiểm tra từ bảng build thật, không ghi0x0/0x8000/0x9000/0xF000/0xA20000/0xC20000.
4. Flash Mode/Size/Frequency: keep. Program, chờ hash verified, Disconnect và reset. Kiểm tra TFT/log phiên bản1.1.4. Bộ nạp hai slot sẽ thay cả hai APP cũ; rollback không còn bản cũ trong slot kia ngay sau USB. Lưu bản cũ ở GitHub để phục hồi thủ công nếu cần.
5. Không đổi bootloader. Firmware kiểm tra hash rollback bootloader v1.1.1 SHA256 `24e49d8d3c86dc61416fcd6eaa6b25324ffdb528966688db85c28b65f8ec0712`. Nếu khác, OTA bị chặn; không tự ép nạp.

## Những bản sau

APP đã nhúng assets/model, không cần ghi vùng assets riêng. Auto OTA kiểm tra GitHub Stable sau ít nhất90giây và mỗi30phút, dùng RSA/SHA256/HTTPS. Chỉ cài bản mới có deploy=true, đúng phần cứng/bảng6MB, motor dừng/khóa và nguồn đã được xác nhận ổn định. Nói “Tèo ơi, kiểm tra bản cập nhật”; xác nhận UPS qua công cụ cấu hình nguồn nếu chưa thiết lập. Không vượt qua khóa an toàn. OTA chỉ ghi APP slot không chạy, giữ NVS/Wi-Fi/Xiaozhi. Rollback cần bootloader hỗ trợ và còn slot cũ; cơ chế chưa kiểm thử trên thiết bị thật.

v1.1.3 dùng policy4MB nên có thể từ chối manifest6MB: USB APP một lần theo trên. Không nạp partition/bootloader để ép OTA.
