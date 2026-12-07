# TÈO Xiaozhi Việt Nam 1.1.3 — sửa boot loop OTA

Kế thừa v1.1.2 afb7f03. Chỉ sửa OTA/network/error recovery và kiểm tra boot/layout; giữ nguyên cải tiến âm thanh, motor, TFT, GPIO, NVS/Wi-Fi/Xiaozhi và RSA. Không đổi bootloader/partition.

Sửa TX HTTP mặc định512 không đủ cho URL redirect GitHub dài; TX tính theo URL có trần, RX1024, buffers lớn PSRAM fallible. Không cấp phát std::string trong C callback, không throw trong lỗi transport. Manifest Stable tải trực tiếp và giới hạn8KB; giữ HTTPS/RSA/SHA. Chờ boot90giây, tạm dừng AI trước OTA TLS, kiểm tra RAM, retry/backoff và phục hồi AI khi lỗi.

Layout6MB user báo không có assets: không ép đổi partition; thiếu assets không tự làm boot health fail. SignedOTA native4MB không được cài trên layout6MB. Phục hồi bằng APP USB; KHÔNG erase hoặc nạp ota_data/partition/assets/full. Giữ ELF/MAP v1.1.3 cho backtrace tương lai.

Đọc BOOTLOOP-REPORT.md và FLASH-INSTRUCTIONS.md. Kiểm thử host/build khác kiểm thử phần cứng. Chưa xác nhận hết boot loop hay rollback trên ESP thật. Không xóa bản cũ.
