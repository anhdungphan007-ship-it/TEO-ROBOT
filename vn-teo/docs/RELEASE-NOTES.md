# TÈO Xiaozhi Việt Nam v1.1.1 — Pre-release audio và signed OTA

Nền v1.1.0 commit83d8ca8823ee473aaab6b98d62037f5a8ec1eabf, upstream137deb6791a93e4571dc6e183d1c0960ed8b22af, ESP-IDF5.5.1 và LVGL9.3 giữ nguyên. Build Ubuntu hosted, không ASUS/self-hosted; không đổi visibility.

## Đã sửa/thêm trong phần mềm

- INMP441: giữ Philips I2S, RX16k/32bit/LEFT, MIC và DAC ở hai controller như v1.1.0. Sửa chuyển đổi32→16 từ `>>12` có gain ngầm16x và clipping sang `>>16` unity; gain25–800% điều chỉnh/lưu NVS, mặc định100%, không tăng mù. Có RMS/Peak/clipping/noise floor ước tính, lỗi RX/TX. Không gửi dữ liệu microphone chẩn đoán lên AI.
- Native AFE/Opus/protocol giữ nguyên; VAD min_speech64ms, hangover240ms, delay128ms, AGC opt-inOFF mặc định và cần reboot để đổi. NS chỉ dùng model upstream có sẵn. Không thay máy chủ, account hoặc activation.
- WAV chẩn đoán theo yêu cầu, tối đa5giây/PCM16mono16k trongPSRAM; khóa tải cục bộ một lần tại Serial, hết hạn60giây. Chỉ một task đọc I2S, không tạo đường đọc cạnh tranh. Chế độ này tạm dừng AI/khóa motor, không thay pipeline streaming thông thường.
- PCM5102A: giữ GPIO13/18/8,32bitPhilips stereo nhân đôi mono; scale volume có giới hạn, volume0 được giữ sau reboot, buffer tĩnh tránh cấp phát mỗi chunk, log short-write/RX/TX thay vì giả thành công. Tone440/1000Hz1giây theo yêu cầu, khóa motor và giữ volume.
- MotorGPIO4/5/6/7 phù hợp 1 L298N mini/2motor, giữ PWM25%,cap40%,default200ms,max3s,ramp/dead-time150ms/STOP/replay gate. Khóa bảo trì riêng không bị mở lại bởi reconnect hoặc kết thúc tác vụ khác.
- Signed OTA native: kiểm tra boot/mỗi30phút, MCPcheck/status/install/auto_install/channel; SemVer đúng, kênh Stable/Testing, không downgrade. Manifest canonicalv3 ký RSA2048-SHA256 bằng khóa Actions đã có; thiết bị chỉ giữ public key. Kiểm TLS/CA, chữ ký, board/GPIO, partition/assets, size/SHA256, descriptor; chỉ ghi slot app dự phòng, không ghi bootloader/partition qua OTA. Tải gián đoạn không chọn boot app mới.
- Rollback được bật trong bootloader mới, SHA256 bootloader thật được ghim trong app. Cần USB migration một lần từ v1.1.0. Partition/assets không đổi, NVS/Wi-Fi/activation/volume giữ nguyên. Kiểm sức khỏe khởi động60giây trước đánh dấu pending app valid; kiểm heap/PSRAM/layout/driver đã khởi tạo, không coi kết nối máy chủ hay dây MIC là bằng chứng kiểm thử phần cứng.

## Blocker và chưa xác nhận

Repo Private; chủ robot xác nhận chưa có server/domain HTTPS. Relay mẫu có sẵn nhưng **chưa triển khai**, không có nguồn OTA hoạt động trên robot; firmware báo blocker và không tự cài. Tự cài mặc địnhOFF; khi bật vẫn cần xác nhận nguồn ổn định mỗi lần cài, không có đo điện áp/pin.

Chưa có WAV/Serial đo từ robot để khẳng định nhận diện tiếng Việt đã tốt hoặc âm thanh đã ổn định. XSMT kéo lên A3V3 qua2,2kΩ đã được chủ robot thử có tiếng nhưng chưa hàn, phần mềm không loại trừ tiếp xúc chập chờn. Chưa thử cắt mạng/điện/rollback end-to-end, chưa thử motor/audio/LCD của v1.1.1 trên thiết bị thật.

AEC/local STOP tiếng Việt chưa có: thiếu đường reference đồng bộ đã kiểm chứng và model STOP phù hợp. Không hứa STOP bằng giọng nói khi loa đang phát. TFT giữ controller/128×160/GPIO v1.1.0 đã chạy; title1.1.1 và tiến trình OTA dùng LVGLnative.

## GPIO giữ nguyên

| Phụ kiện | GPIO |
|---|---|
| MIC SCK/WS/SD |17/15/16;L/R→GND;3V3|
| DAC BCK/LRCK/DIN |13/18/8;SCK→GND;XSMT→A3V3 qua2,2kΩ|
| L298N INT1/INT2/INT3/INT4 |4/5/6/7;trái OUT1/2,phải OUT3/4|
| TFT SCK/MOSI/DC/RESET/CS |12/11/10/9/14|

FULL BIN có nhãn FACTORY-ONLY, chỉ chip trắng; không dùng nó nâng cấp vì padding ghi đè NVS. ZIPUSB sparse mới là đường nâng cấp giữ dữ liệu. Đọc FLASH-INSTRUCTIONS.md và OTA-PRIVATE.md.

Tham khảo chính: datasheet TDK INMP441 (I2S24bit two's complement), Espressif ESP-SR VAD và ESP-IDF OTA rollback. Kết luận clip16x xuất phát từ mã nguồn và kiểm thử số học, không phải đo tín hiệu thật.
