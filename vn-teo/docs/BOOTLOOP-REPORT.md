# v1.1.3: điều tra boot loop OTA v1.1.2

## Bằng chứng

APP v1.1.2 SHA256=e5374a25cc263463abea7889c47990432283fbfd44553ad82b94a60a43dcb9d5, app descriptor ELF SHA256=3c0ce4be33e1511723faf4c802bddb51b6442605fda99b34841f5a722c8aae82, khớp prefix trong log robot. Release không lưu ELF/MAP v1.1.2; không khẳng định đã symbolicate chính xác các PC. v1.1.3 sẽ giữ ELF/MAP đúng bản build.

ESP-IDF5.5.1 components/esp_http_client/esp_http_client.c, http_client_prepare_first_line: Out of buffer phát khi request line (path+query) vượt buffer_size_tx. v1.1.2 chỉ đặt buffer_size RX4096; TX giữ mặc định512. Redirect CDN GitHub dùng URL có query chữ ký dài nên có thể vượt512. Phép đo HTTPS thật ngày07/12/2026 với đúng endpoint manifest ghi nhận các hop302/302/200, URL CDN907byte, header tổng từng hop5555/5688/753byte, manifest1136byte. URL cuối vượt TX mặc định512 nhưng nằm trong giới hạn mới; chứng chỉ HTTPS được xác thực bằng trust store. Đây là lỗi cấu hình đã xác định trong mã; không phải bằng chứng RX body quá lớn.

v1.1.2 còn giữ nguyên JSON Releases tới262144B và cây cJSON chứa toàn bộ assets khi mở thêm TLS để tải manifest. Callback Location dùng std::string cấp phát; lỗi HTTP dùng exception; báo lỗi cũng cấp phát. Chưa có ELF để kết luận PC abort thuộc chính xác hàm nào. v1.1.3 loại đường lỗi HTTP cần throw/callback allocation, kiểm tra RAM và test các đường lỗi cấp phát.

## Sửa

- TX theo độ dài URL+64, tối thiểu1024, URL tối đa6144; RX1024. Location/currentURL/body cấp phát fallible từ PSRAM, không tăng mù RX/TX trong SRAM.
- C callback không cấp phát C++ và noexcept; mọi HTTP init/open/header/read lỗi trả kết quả lỗi, RAII đóng client và giải phóng cả lỗi constructor.
- Tải trực tiếp manifest Stable qua releases/latest/download, không tải JSON metadata/assets lớn. Manifest≤8192B, header tổng≤16384B, redirect≤4, cert HTTPS+RSA+SHA256 giữ nguyên.
- Deadline giao dịch20giây, timeout mỗi thao tác8giây; thao tác đang blocking có thể vượt deadline tới một timeout. Không chờ vô hạn.
- Chờ90giây sau boot; đợi motor/âm thanh yên; tạm dừng WSS/hội thoại trước OTA TLS; chỉ kiểm tra khi RAM nội≥64KB, khối lớn≥16KB, PSRAM≥128KB. Không đủ thì phục hồi AI và hoãn.
- Retry30/60/120/...giây, tối đa30phút. Kiểm tra thành công tiếp theo sau30phút; yêu cầu giọng nói giữ nguyên. Catch-all và báo lỗi không ném exception ra worker. Không restart trong đường kiểm tra lỗi; restart chỉ sau cài app đã xác minh thành công.
- Boot health phân biệt layout4MB/nativeassets với layout6MB/khôngassets. Thiếu assets không tự làm rollback; vẫn từ chối gói signedOTA sai layout. Không đổi partition, bootloader, MIC/DAC, GPIO, NVS hoặc account.

## Bảo toàn assets khi đóng gói

Lần compile đầu thành công nhưng hash assets sinh lại không khớp bản nền, nên bước đóng gói chặn phát hành. Trình pack model upstream dùng os.walk không sắp xếp; thứ tự file có thể làm thay đổi binary. Pipeline nay ghim chính xác assets322459byte từ Releasev1.1.2 bằng SHA25645e97ec8..., vẫn giữ nguyên assertion tương thích. File này chỉ dùng kiểm tra tham chiếu trong CI, không phát hành hay ghi assets lên robot6MB. Mã runtime không đổi cho lần sửa đóng gói này.

## Kiểm thử

Host HAL biên dịch trực tiếp implementation Http/Text của firmware, bơm URL redirect dài, TLS/init/header lỗi, header/Location quá dài, mạng ngắt/truncated, manifest quá lớn, thiếu PSRAM từng allocation, std::bad_alloc, deadline và redirect không tin cậy/vòng lặp. Kiểm tra giải phóng client/buffer sau mọi lỗi, resource/backoff/layout. Kiểm thử RSA/tamper/size/version và motor/audio cũ giữ nguyên.

Các phép thử này và build không chứng minh thiết bị đã hết boot loop, rollback thật hay chất lượng âm thanh. Cần theo dõi robot thực tế sau nạp. Không xóa Release cũ trước khi ổn định.
