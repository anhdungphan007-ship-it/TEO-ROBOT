# Phục hồi boot loop v1.1.2 → v1.1.3 bằng ESP Tool

Firmware APP mới giữ nguyên GPIO, NVS, Wi-Fi, Xiaozhi và khóa ký. Không thay bootloader.
Bảng phân vùng trên robot được báo ota_0=0x20000/6MB, ota_1=0x620000/6MB, robot_data=0xC20000. Không nạp bảng native4MB/assets vào thiết bị này: assets0xA20000 sẽ nằm trong slot ota_1 thực tế.

1. Ngắt nguồn motor, cấp nguồn ESP ổn định. Laptop vẫn nối Wi-Fi nhà.
2. Mở https://espressif.github.io/esptool-js/ bằng Chrome. Stop Console nếu đang chiếm COM, rồi Connect.
3. Nếu boot loop làm khó kết nối: giữ BOOT, bấm rồi thả RESET, sau đó thả BOOT để vào chế độ nạp.
4. Giữ Mode/Frequency/Size=`keep`. **KHÔNG chọn Erase all, KHÔNG bấm Erase Flash.**
5. Chọn `teo-xiaozhi-vn-1.1.3-app.bin` ở `0x20000`. Nếu boot log xác định app đang chạy tại `0x620000`, chọn offset đó. Khi không xác định được slot đang chọn, dùng cùng APP BIN ở cả `0x20000` và `0x620000`; cách này giữ cấu hình nhưng ghi đè cả hai bản app, vì vậy không còn bản cũ khác phiên bản để fallback ngay sau USB.
6. Không thêm ota_data, bootloader, partition-table, assets hoặc full BIN. Gói phục hồi chỉ cung cấp APP.
7. Program, chờ hash verified, Disconnect rồi bấm RESET.

## Kiểm thử trên robot

- Theo dõi ít nhất5phút: không lặp reset ở mốc16giây. OTA lần đầu chờ ít nhất90giây, đợi kết thúc hội thoại và đủ RAM; kiểm tra thất bại chỉ báo lỗi/backoff và tiếp tục AI.
- Thử hội thoại/MIC/loa/TFT như v1.1.2. Chưa cấp nguồn motor trong phép thử phục hồi đầu tiên.
- Ngắt Wi-Fi rồi nối lại: robot phải phục hồi hội thoại, không reboot vì OTA.
- Nói “kiểm tra bản cập nhật”. Có thể phải chờ hết lượt nói. Giữ chứng chỉ/RSA/SHA256.
- Với bảng6MB không có assets, gói OTA native4MB sẽ bị từ chối an toàn. Đây không phải lỗi boot; không sửa bảng phân vùng để ép OTA. Cần gói tương thích đúng layout trước khi cho cài tự động trên layout6MB.

## Rollback

Bootloader v1.1.1 có rollback được giữ nguyên. App OTA mới ở trạng thái PENDING_VERIFY được kiểm tra sức khỏe sau60giây; crash/reset trước khi xác nhận sẽ để bootloader xử lý rollback nếu còn app cũ hợp lệ. Nạp USB trực tiếp thường giữ trạng thái otadata cũ, không tự tạo PENDING_VERIFY. Ghi APP vào cả hai slot cũng không giữ bản cũ. Chưa kiểm thử rollback/mất điện thực tế trên robot.

Release có BUILD-REPORT, FLASH-OFFSETS và ELF/MAP đúng v1.1.3 để giải mã lỗi sau này. ELF của v1.1.2 không còn trong Release/Artifacts, nên chưa thể giải mã chính xác địa chỉ abort cũ.
