# Phạm vi và bằng chứng v1.2.5

Đây là nâng cấp từ đúng7a21098 (motorfix.1), không dùng1.2.3/1.2.4. Nền vẫn tạo player và task media, khởi tạo FFT buffers và cache ảnh mặc dù giao diện mặt robot không cần; cảm biến/guard mặc định tắt,servo chưa xuất PWM boot và TFT128×160. Những điều này được xác minh từ mã nền, không suy ra từ cảm giác lag.

Thay đổi: loại media tận gốc khỏi runtime/CMake/dependency roots,giảm bộ nhớ màn hình, cố định160×128hardware rotation; state machineECHO/10cm/clear1s dùng Hardwaretask cũ. Không tự hành. Policy motor giữ nguyên, chỉ thêm hàm đọc trạng thái. Cấu hình và hàm MIC/AFE/Opus được kiểm tra so với fixture nền; thư viện âm thanh dùng đúng bản đã phát hành.

Không có đo thiết bị thật trong phiên này. Không khẳng định đã hết AFE Full/Empty, tiếng giật, mất pixel hoặc phanh kịp. Đã triển khai gửi chào qua giao thức hiện có nhưng cần máy chủ hỗ trợ text detection; phải phân biệt send accepted/TTS received/PCM transferred/âm thanh nghe thật.
