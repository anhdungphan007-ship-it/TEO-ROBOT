# Public signed OTA

Nguồn duy nhất: GitHub Public Releases anhdungphan007-ship-it/TEO-ROBOT. Không PAT/relay trên robot. API releases/latest phải trả bản không draft/prerelease, tag teo-xiaozhi-vn-vX.Y.Z; manifest v3 được ký RSA2048 bằng Secret TEO_OTA_SIGNING_KEY hiện hữu. Khóa công khai giữ nguyên v1.1.1.

Kiểm tra sau ít nhất90giây boot, motor/âm thanh yên, tạm dừng WSS trước TLS và đủ RAM. Sau kiểm tra thành công, lặp30phút; lỗi retry backoff30/60/120/...giây, tối đa30phút. Chỉ Stable, phiên bản mới hơn; không Testing. Auto-install mặc định bật cho cài đặt mới; lựa chọn đã lưu được giữ nguyên. Lệnh kiểm tra qua STT/MCP yêu cầu cài khi đủ an toàn, không cần xác nhận lại mỗi lần.

Nguồn không có ADC: không tự tuyên bố pin ổn định. Robot hoãn cài nếu chưa có xác nhận nguồn phiên hoặc UPS đã được xác nhận. Motor đang chạy/hội thoại đang nói thì hoãn. Khi bắt đầu OTA, khóa motor và dừng hội thoại. Kiểm tra HTTPS chứng chỉ, host redirect cho phép, chữ ký toàn bộ trường, SHA256, size, image project/version, flash/PSRAM, partition/assets/bootloader hash. Chỉ ghi slot app không chạy.

Bootloader v1.1.1 được giữ nguyên theo SHA256; firmware mới không hủy rollback ngay khi boot. Sau 60 giây kiểm tra bố trí app4MB hoặc6MB/bootloader/display/codec và RAM nội; lỗi sức khỏe kéo dài yêu cầu rollback sau120giây, reset/crash trước khi xác nhận do bootloader xử lý. Đây là kiểm tra sức khỏe phần mềm cơ bản, không chứng minh MIC/TFT/motor vật lý. Mất nguồn, bad image, rollback thực tế phải kiểm thử trên ESP32. Không ghi bootloader/partition/NVS bằng OTA.

Phiên bản phát hành sau: đổi profile/VERSION, dùng cùng pipeline. Package lấy VERSION tạo tên BIN, manifest Stable, ký và verify bằng public key trước khi upload. Không đánh dấu Testing là Stable. Gói signedOTA native4MB/assets không được cài trên layout6MB khôngassets. Không sửa bảng vật lý để ép tương thích. Private key chỉ cấp cho bước ký qua Actions Secret, không đóng gói key.

CI kiểm thử chữ ký sai/tamper mọi trường, version/compatibility, stream bị ngắt/sai size/hash, hostHTTPS, nguồn, jitter; không tuyên bố kiểm thử thiết bị. Quét lịch sử và Release assets trước public. Public key không phải private key. Các delimiter PEM hằng số của mbedTLS không phải khóa.
