# TÈO Xiaozhi VN v1.1.1 — nâng cấp giữ dữ liệu

Board ESP32-S3 N16R8, Flash16MB/PSRAM8MB. Từ native v1.1.0 đã chạy thực tế; không phải hướng dẫn chuyển từ firmware TEO Dashboard đời cũ.

## USB migration bắt buộc để hỗ trợ rollback

v1.1.0 không bật rollback trong bootloader. Chỉ nạp app có CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE không làm bootloader cũ tự có khả năng rollback. v1.1.1 tạo bootloader có rollback, ghim SHA256 của chính binary đó vào app và kiểm tra bootloader thật trong flash trước khi cho cài OTA.

1. Tắt nguồn motor riêng; kê bánh cao; giữ nguồn ESP32 ổn định trong lúc nạp. Kết nối USB và mở ESP Tool. Chọn ESP32-S3, DIO, Flash16MB. Không chọn Erase Flash.
2. Giải nén `teo-xiaozhi-vn-1.1.1-usb.zip`, đối chiếu SHA256SUMS-USB.txt.
3. Nạp theo FLASH-OFFSETS.json được tạo từ kết quả build thực tế:

| File | Offset native dự kiến, phải đối chiếu JSON |
|---|---|
| bootloader.bin | 0x0 |
| teo-xiaozhi-vn-1.1.1-app.bin | 0x20000 |
| cùng app.bin ở slot thứ hai nếu chưa biết slot đang chọn | 0x620000 |

Gói sparse ghi app ở cả hai slot để không sửa otadata. Nếu đã xác định chắc chắn slot đang chạy, chỉ cần app ở slot đó, cùng bootloader mới. Không nạp lại partition-table.bin hoặc ota_data_initial.bin. Assets của v1.1.1 phải trùng v1.1.0 để phát hành; không cần ghi lại assets. Kiểm SHA và offset từ Release, không dùng offset suy đoán của board khác.

Không ghi NVS `0x9000+0x6000`, robot_data `0xC20000+0x3E0000`. Bảng phân vùng native giữ nguyên: ota_0 `0x20000/4MB`, ota_1 `0x620000/4MB`, assets `0xA20000/2MB`. Không tự xóa NVS. Wi-Fi, kích hoạt Xiaozhi và âm lượng trong namespace cũ được giữ; chỉ thêm teo_audio_v111 và teo_ota_v111. Không yêu cầu ghép lại nếu NVS còn hợp lệ.

## Cảnh báo FULL BIN

`teo-xiaozhi-vn-1.1.1-FACTORY-ONLY-full.bin` là merged BIN cho chip trắng/mới, offset0. Padding của nó đi qua NVS. **Không dùng FULL BIN để nâng cấp robot đang có Wi-Fi/tài khoản**, vì sẽ ghi đè cấu hình. FULL BIN không nằm trong ZIP migration an toàn. Không Erase Flash khi nâng cấp.

## Kiểm tra sau nạp

- Lần đầu để motor tắt. Xác nhận v1.1.1, Wi-Fi cũ, Xiaozhi cũ, tiếng Việt, TFT. Không đổi máy chủ hoặc tài khoản.
- Xem Serial: RMS, Peak, clipping, noise_est, RXerr, TXerr, TXbytes mỗi5giây khi có tín hiệu. Gain mặc định1x; v1.1.0 dùng dịch phải12, v1.1.1 dùng16 để bỏ khuếch đại ngầm16x. Nếu quá nhỏ, chỉnh gain dựa trên phép đo, không mặc định đẩy lên.
- Nếu MIC nhận sai và khó ra lệnh, nhập `TEO_MIC_TEST` qua Serial để yêu cầu thu WAV; hoặc `TEO_DAC_TEST 440` / `TEO_DAC_TEST 1000` để phát tone. Chế độ chẩn đoán không tự bật; cần STT yêu cầu mới hoặc lệnh USB Serial.
- Yêu cầu “kiểm tra micro/thu WAV”: thu tối đa5giây PCM16 mono16k, khóa motor, tạm dừng hội thoại. Đây chỉ là chế độ chẩn đoán, hội thoại thường vẫn streaming Opus. Tệp không được gửi lên AI.
- Lấy khóa tải một lần tại Serial và tải cục bộ trong60giây: `curl -H 'X-TEO-Diagnostic: KEY-TU-SERIAL' http://IP-ROBOT:8089/mic.wav -o mic.wav`. HTTP chỉ dùng chẩn đoán LAN theo yêu cầu; khóa không gửi trong MCP, không có API liệt kê/đọc NVS. Không bật test khi không cần, không chia sẻ WAV riêng tư.
- Thu hai mẫu cùng câu, khoảng15–20cm và50–80cm, loa tắt; nghe WAV xem méo, cắt chữ, nhiễu, âm lượng. Chưa có mẫu thật để kết luận nhận diện đã tốt.
- Gain MIC lưu NVS qua self.audio.mic_gain (percent100=1x,25–800). AGC mặc địnhOFF; tool self.audio.mic_agc lưu lựa chọn, áp dụng sau reboot. Native NS chỉ dùng model có sẵn, không thay model/tài khoản; VAD min_speech64ms, hangover240ms, delay128ms. Chưa tuyên bố tối ưu tiếng Việt từ kiểm thử host.
- “Kiểm tra loa440Hz/1000Hz”: phát tone1giây có envelope nhẹ, khóa motor. Giữ âm lượng đang lưu, không ép tăng. Volume0 được giữ sau reboot. Chưa xác nhận âm lượng lúc to lúc nhỏ đã hết: điện trở2,2kΩ A3V3–XSMT chưa hàn nên còn nguyên nhân phần cứng.
- Cấp nguồn motor và kê bánh: thử tiến/lùi/trái/phải/dừng,200ms mặc định, PWM25%/cap40%, tối đa3giây. Thử câu phủ định/câu hỏi và ngắt Wi-Fi. Không có encoder: chỉ xác nhận PWM.

## OTA

Xem OTA-PRIVATE.md. Chủ robot chưa có server/domain, client sẽ báo nguồn Private chưa cấu hình và không cài. Không dùng /ota cũ của v1.1.0 (đã tắt); v1.1.1 lên bằng USB migration này. Không có PAT trong firmware và không đổi repo Public.

Khi relay được triển khai/provision sau này, kiểm tra khởi động/mỗi30phút; hỗ trợ lệnh nói kiểm tra/version/cập nhật/bật-tắt tự cài/kênh Stable/Testing. Nguồn phải được người dùng xác nhận ổn định; không có đo phần trăm pin. Motor dừng và bị khóa toàn bộ OTA; không cài khi đang hội thoại. Chữ ký, SemVer, board/GPIO, partition/assets, kích thước, SHA256 và descriptor phải hợp lệ trước chọn boot slot mới. App pending được đánh dấu valid sau kiểm tra khởi động; boot lỗi/reset trước xác nhận có rollback. Chưa thử mất điện/rollback trên robot thật.

AEC và STOP tiếng Việt cục bộ chưa triển khai: MIC hiện một kênh, không có reference loa đồng bộ đã kiểm chứng; model wakeword native không phải model STOP tiếng Việt. Không hứa nghe STOP lúc loa đang phát. Dùng công tắc nguồn motor khi cần dừng khẩn; timer vẫn độc lập AI.
