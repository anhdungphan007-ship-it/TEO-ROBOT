# Cập nhật v1.1.5 → v1.1.6

## Wi-Fi ưu tiên, không xóa cấu hình

Giữ Wi-Fi có Internet, UPS ổn định; dừng motor và media. Nếu chưa cấu hình nguồn: nói “UPS duy trì nguồn ổn định cho cập nhật” khi đúng thực tế. Xác nhận được lưu, không phải đo điện áp.

Trên v1.1.5 dùng câu cũ “Tèo ơi, kiểm tra bản cập nhật” hoặc tool self.ota.install. Chờ sau boot ít nhất90giây và hết lời AI. Manifest/RSA/table/bootloader dùng nguyên policy v1.1.5; kiểm tra phần mềm chấp nhận1.1.6. Không yêu cầu USB khi client cũ hoạt động và mọi gate tương thích. Nếu STT cũ không gọi được OTA do lỗi VAD, lấy log rejection trước; không giả định chỉ manifest là đủ.

Sau khi lên1.1.6: nói “Tèo, cập nhật phần mềm đi.” Lệnh thủ công không cần bật Auto OTA lại; robot dừng motor/media rồi chờ an toàn, kiểm tra Stable, tải/xác minh/cài/reboot khi có bản mới. Auto OTA định kỳ30phút chỉ khi bật. Nếu nguồn chưa xác nhận/brownout, sai chữ ký/size/SHA/layout hoặc thiếu RAM, phải hoãn/báo lỗi. Không bỏ gate.

Xem version thực sau reboot và self-test60giây. Hiển thị yêu cầu hoặc100% tải chưa có nghĩa phần cứng đã hoạt động ổn định. Rollback phụ thuộc bootloader hash và slot cũ tốt.

## USB phục hồi một lần khi client cũ không thực hiện được OTA

Chrome: https://espressif.github.io/esptool-js/ . Dừng nguồn motor, nối cổng COM ESP32. Không Erase Flash, không Erase All. APP đúng Release tại0x20000 nếu đang boot ota_0, hoặc0x620000 nếu đang boot ota_1 theo Serial. Nếu không xác định slot, có thể ghi APP vào cả hai địa chỉ theo FLASH-OFFSETS.json, nhưng sẽ mất bản cũ trong hai slot để rollback ngay sau USB. Không nạp bootloader/table/otadata/assets; không ghi0x9000 hoặc0xC20000. Offset phát hành được kiểm tra từ build thực và table6MB. Không dùng merged/full BIN cho nâng cấp giữ dữ liệu.
