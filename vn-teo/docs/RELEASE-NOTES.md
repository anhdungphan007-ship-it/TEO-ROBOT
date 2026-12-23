# TÈO v2.0.2 – WIFI CONTROL & MOTOR (Testing)

Base v2.0.1-testing, 7862a440b55951b8343af947de3edf6d0620bcf3. Không đổi GPIO, upstream Tiểu Trí, âm thanh, bootloader, NVS và partition.

- Chrome cùng Wi-Fi: nói “Bật điều khiển Wi-Fi” hoặc Serial TEO_WEB_ON. Mở IP:8080 hiện trên TFT/Serial, nhập PIN 8 chữ số. Một phiên điều khiển; tắt web hoặc khởi động lại để ghép phiên khác. Không mở cổng ra Internet. HTTP không mã hóa: chỉ dùng LAN tin cậy.
- Giữ nút tiến/lùi/trái/phải, nhả dừng. Mất heartbeat 500ms dừng. Chuyển Thủ công/Tự hành và tốc độ từ điện thoại; STOP khẩn cấp khóa. Tự hành chỉ chạy nếu bật rõ ràng, không phụ thuộc Internet.
- 13 mức PWM đặt 40–100%, bước5; tự hành mặc định60%, tối đa75%, né từ 30–47cm theo tốc độ; quay tối đa60%, lùi40%. Phanh cứng ≤10cm/Mất ECHO. Ramp khởi động nhanh hơn cho tự hành và web. Tiến bằng voice/web dùng navigator và hạn thời gian. PWM không phải tốc độ thực.
- Nếu cả 3 hướng chật: lùi 1 lần tối đa2s, chỉ nếu có tiến thẳng gần đây, chính diện >10cm và ECHO hợp lệ; thời gian lùi không quá nửa thời gian tiến tích lũy; đo lại. Không có cảm biến sau, không xác nhận đường phía sau an toàn; giám sát trực tiếp, không dùng gần cầu thang.
- Hạn chế cập nhật hình trong 300ms khi servo chuyển góc; không chứng minh hết sọc do sụt nguồn/nhiễu điện.
- Web mặc định OFF; chỉ tạo task HTTP khi bật; kiểm tra RAM trước khi bật và tự tắt khi thiếu RAM. RAM runtime chưa đo.
- APP-only USB, không erase, active slot 0x20000 hoặc 0x620000, không merged.bin. Không Stable; chưa thử robot thật.
