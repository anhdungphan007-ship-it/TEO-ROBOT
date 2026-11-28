# Tiếp tục trên ASUS bằng một launcher

Chrome được kết nối chỉ điều khiển trang Web, không cung cấp quyền chạy terminal/đọc ổ F:/COM. Repo hiện chưa có self-hosted runner cho TEO-ROBOT. Không dùng runner GitHub-hosted và không sửa runner EMR. Địa chỉ Dashboard lịch sử 192.168.4.1 chưa truy cập được trong phiên này.

Đã chuẩn bị `START-ASUS.cmd` và `scripts/asus_bridge.py` để người dùng mở một lần trên ASUS. Đây là mã nguồn đang review trong nhánh nâng cấp, không phải firmware đã build.

1. Tải ZIP nhánh v0.3.0, giải nén trên ASUS; không ghi đè thư mục build đang có.
2. Mở `START-ASUS.cmd`. Launcher chỉ tìm Python đã có; không cài phần mềm, không đổi ExecutionPolicy/PATH hệ thống, JDK/Flutter/Android SDK. Python helper chỉ bind loopback `127.0.0.1` và tạo mã phiên riêng. Trình duyệt mở trang **Tèo ASUS Local Build**. Giữ cửa sổ launcher mở.
3. Helper chỉ có hành động cố định: inspect/backup/build/flash/monitor. Không có chạy lệnh tùy ý hoặc API đưa đường dẫn bên ngoài vào shell. HTTP state/action cần mã phiên, đúng Host và Origin. Không chia sẻ URL có mã phiên. Đóng launcher sẽ dừng helper.
4. Agent có thể điều khiển các nút qua Chrome. Người dùng cần trực tiếp ngắt pin motor/đèn, kê bánh, nối cổng COM USB của mạch vào ASUS và đánh dấu xác nhận vật lý. Không giả định COM9.
5. Inspect tìm ESP-IDF hiện có trong biến IDF_PATH và thư mục Espressif/ESP32-Build đã định; chỉ export trong tiến trình con. Không tự cài mới nếu không tìm thấy.
6. Backup xác nhận S3 + Flash16MB + MAC rồi đọc 16 MB vào `F:\APK-Build\TEO-ROBOT\backups\...`. Dump có cấu hình riêng nên không upload GitHub/Library. Nhận diện partition, app version/project và boot mode; CRC OTA metadata dùng cách của Espressif otatool. Đây là thông tin từ Flash, còn runtime phải kiểm tra Serial sau.
7. Build tạo staging theo hash của nguồn trong thư mục TEO-ROBOT riêng. Không ghi đè nguồn/cấu hình cũ. Dùng sdkconfig hiện có nếu có và giữ bootloader flash mode quan sát được từ backup; giữ bootloader khi nạp. Chưa xác minh PSRAM runtime hoặc config mạch khác thì không kết luận ổn định.
8. Nếu project hiện tại không phải `teo-robot-n16r8`, helper từ chối build/flash thay thế để tránh mất firmware AI khác. Phải tích hợp adapter vào nguồn thực đó trước.
9. Khi Flash: kiểm tra lại MAC/COM, SHA256, chip/version binary, sơ đồ phân vùng, ghi app vào slot OTA còn lại, verify, dùng otatool của SDK chọn slot. Không erase_flash toàn bộ, không ghi bootloader/partition table/NVS/bản đồ. Backup giữ khả năng phục hồi thủ công. Chưa gọi thành công runtime chỉ vì write/verify thành công.
10. Serial monitor 12 giây che token/password trong log Web. Nhấn RESET trên mạch khi cần lấy boot log. Kiểm tra version 0.3.0, Wi-Fi/IP, PSRAM, reset reason, Web, GPIO và STOP. Chỉ thử motor sau khi người dùng xác nhận điều kiện an toàn; đèn cần xác nhận riêng. Không tự tăng cấp thành bản phát hành final.

Bản build cục bộ tạo `BUILD-REPORT-local.json`; chưa có manifest OTA có chữ ký vì khóa riêng đang ở Actions Secret và không thể đọc ngược từ GitHub. Không tự thay khóa tin cậy hay công bố OTA là đã ký. Sau khi xác minh local pipeline sẽ chọn cách ký phù hợp, có thể dùng runner ASUS riêng khi người dùng cấp phép thiết lập; không dùng GitHub-hosted runner.

## Kiểm tra đã chạy ngoài ASUS

Host unit tests cho thuật toán/safety, Python helper security/parser, cú pháp JS. **Đây không phải firmware build trên ASUS.** Các bước COM/backup/build/flash/Serial vẫn chờ launcher được mở trên máy người dùng.
