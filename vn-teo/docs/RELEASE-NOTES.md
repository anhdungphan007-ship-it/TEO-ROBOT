# TÈO v2.0.1 Testing – Smart Motor & Web Control

Nền v2.0.0 ba152849210f4f9ceb2f27648598a5092584fc5b. Không đổi GPIO, cấu hình Wi-Fi/Xiaozhi, âm thanh, phân vùng hoặc NVS.
- Tiến/lùi mặc định 2 giây; quay trái/phải 1 giây. Nói rõ “liên tục” mới cho phép chạy không thời hạn trong phiên điều khiển an toàn.
- Motor chung Serial/STT/MCP/HTTP; vé MCP chỉ truyền nội bộ, không nằm trong schema, không lặp lệnh STT.
- Tự hành cấp 1, dừng trước 30 cm, quét và đánh giá lại; ECHO lỗi dừng, không tự lùi mù. Ngưỡng bảo vệ cuối 10 cm; tiến thủ công thêm khoảng phanh theo cấp.
- Web cổng 8080, mã 8 số hiện trong Serial/TFT khi mở server, một client, yêu cầu POST có mã và heartbeat 450 ms. Chrome trên cùng Wi-Fi; không chuyển tiếp cổng ra Internet. Nếu RAM thấp server tắt và thử lại; motor web dừng.
- Thông báo tự động chỉ TFT/log, không gửi text dài bằng detect. Giữ AFE/Opus/TTS.
- APP-only; Testing, chưa xác minh phần cứng. Kiểm tra bánh xe nâng khỏi mặt đất trước, rồi thử tại khu vực trống với công tắc nguồn dễ tiếp cận. Không erase Flash/NVS.
