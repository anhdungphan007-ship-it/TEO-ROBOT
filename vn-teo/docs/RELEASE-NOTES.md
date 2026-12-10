# TÈO Xiaozhi Việt Nam v1.1.7 — kiểm thử

Kế thừa v1.1.6 ở commit `74be5a1e4e78ed5a13f4cbc28d362d081d5c3bc0`.

## Reset khi mở VOV3 và MP3

ELF v1.1.6 tải từ Release có SHA256 `e8a17c87f42fc70bff33d80c3d6f549af1c54f6029ce3cb5151f8c7652cc8744`. Tiền tố khớp log robot. Kết quả `xtensa-esp32s3-elf-addr2line -a -f -C -i`:

| PC | Hàm | Tệp và dòng |
| --- | --- | --- |
| 0x40386bc9 | panic_abort | panic.c:469 |
| 0x40386b91 | esp_system_abort | esp_system_chip.c:87 |
| 0x4038e876 | abort | abort.c:38 |
| 0x421b5f67 | __cxxabiv1::__terminate | eh_terminate.cc:48 |
| 0x421b5f9c | std::terminate | eh_terminate.cc:58 |
| 0x421b6077 | __cxa_throw | eh_throw.cc:98 |
| 0x4202af5a | Control | teo_full.cc:127 |

Cả hai lần rơi vào nhánh dưới 65.536 byte RAM nội trước khi tạo luồng media. Lệnh `throw` đi tới `std::terminate()`. Backtrace không đủ để xác định vì sao bộ unwind không tới khối catch. Nhánh thiếu tài nguyên và từ chối URL giờ trả lỗi qua luồng dừng media và tiếp tục hội thoại. Giữ ngưỡng media và kích thước buffer. Cần xác minh khả năng phát trên thiết bị dưới cấu hình RAM đã ghi nhận.

## Motor và TeoOTA

- Serial `TEO_MOTOR_TEST L 20` hoặc `TEO_MOTOR_TEST R 20` chạy độc lập với STT. Các mức hợp lệ là 20, 30 và 40%. Mỗi xung tối đa 500 ms, có ramp và khoảng ngắt 150 ms. Kê bánh khỏi mặt đất. Dừng bằng GPIO38 hoặc `TEO_MOTOR_STOP`. Log ghi chân, duty, thời gian và lý do dừng. Cần đo PWM và thử tải thực để xác định nguyên nhân motor không quay.
- TeoOTA GitHub cần 65.536 byte RAM nội, khối liên tục 16.384 byte và PSRAM 131.072 byte. Log v1.1.6 hụt 8.557 byte RAM nội ở lần thử đã cung cấp. Yêu cầu OTA thủ công khóa các đường mở lại hội thoại, ghi tài nguyên thực tế và thử lại có giới hạn. Giữ nguồn xác nhận, HTTPS, RSA, SHA256 và rollback.

## Xác minh

Kiểm thử host/HAL và build không đại diện cho kiểm thử trên ESP32. Cần thử VOV1/2/3, MP3 URL, Internet Archive, tạm dừng, tiếp tục, chuyển bài, GPIO38, hội thoại luân phiên với media, PWM hai motor và OTA một lệnh trên robot. Chưa có kết quả thiết bị cho v1.1.7.
