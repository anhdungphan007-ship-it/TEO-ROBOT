# Kiểm toán bộ nhớ v1.2.1 Testing

Mẫu v1.2.0 Lightweight trên robot ghi nhận PSRAM rảnh 8.264.244 byte lúc nghe và SRAM nội thấp nhất 27.807 byte lúc thử phát nhạc. MIN là mốc kể từ khi khởi động. So sánh heap trước và sau phải dùng cùng chế độ và nội dung trên cùng robot.

| Thành phần | Phân bổ và thay đổi |
|---|---|
| MP3 và media | Khối nén và input MP3 đã ở PSRAM. PCM đầu ra decoder 4.608 byte và PCM đã resample đang chờ I2S được cấp phát PSRAM rõ ràng. RAII thu hồi khi phát xong, lỗi hoặc dừng. Không đổi dung lượng hàng đợi, sample rate hoặc phép chuyển đổi. |
| AFE, Opus và TTS | AFE đã chọn phân bổ ưu tiên PSRAM. Giữ queue TTS và Opus như cũ. Loại ứng viên khung im lặng theo VAD ở đầu vào hội thoại và giữ nhịp Opus. |
| I2S và TFT | Giữ DMA và vùng staging của driver. Font và tài nguyên cố định nằm trong APP. Giữ DMA TFT và LVGL; giao diện dùng các đối tượng nhẹ, không còn FFT. |
| Mạng | Giữ Wi-Fi, MQTT và TLS của AI. Hai bộ đệm URL/redirect của HTTP media đã được đặt PSRAM. Giữ bộ đệm TLS nhỏ và dự trữ RAM nội 64 KiB trong bản Testing để tránh đổi chính sách mạng nền. |
| Tác vụ | Stack hiện có ở SRAM nội. Không tạo task mới. TEO_MEMORY in stack high-water từng task và thống kê heap. |
| Flash | Cùng bootloader và phân vùng. BUILD-REPORT.json so sánh APP, DRAM .data/.bss với bản v1.2.0 Lightweight. size-components.txt và size-files.txt chi tiết đến từng thư viện/tệp. |

Gõ `TEO_MEMORY` ở Serial 115200 khi robot đứng yên. Số Flash reserved là vùng địa chỉ đã dành đến cuối bảng phân vùng, bao gồm boot và khoảng trống. Dung lượng app trong từng slot là kích thước ảnh đọc từ metadata. Dung lượng dữ liệu NVS tính theo entries, chỉ hiện khi hệ thống có thống kê của phân vùng đó. Các vùng heap DMA và SRAM nội có thể chồng nhau.

Để xem phân mảnh và rò rỉ, lấy mẫu sau boot, khi nghe, khi phát MP3 và sau 10 vòng phát/dừng về cùng trạng thái nghe. So sánh SRAM nội free/largest/free_blocks, PSRAM free, mức tối thiểu và stack từng task. Mốc tối thiểu có thể chỉ giảm và không phải chỉ báo rò rỉ nếu heap lúc nghỉ phục hồi. Chưa có số đo runtime v1.2.1 trên robot.
