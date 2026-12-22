# Kiểm tra bộ nhớ v1.2.5

Bỏ task media_control8192byte stack; không tạo task riêng cho mắt,chào,servo hoặc mỗi cảm biến. Giữ hardware task4096 và Serial4096. Timer LVGL80ms dùng chung, chữ kiểm tra400ms. ECHO ISR chỉ chốt số nguyên; lọc3mẫu/state machine không cấp phát heap. Chỉ giữ xung TRIG10µs bắt buộc, không đợi ECHO blocking.

Bỏ3mảng FFT512float và2mảng1152int16 (10752byte PSRAM theo mã); bỏ image cache tối đa2MB (giới hạn không phải số RAM đã cấp). DMA LVGL giữ nội bộ, một dải20hàng:5120→6400byte do rộng160. Không có framebuffer xoay. QR cấu hình mạng chỉ cấp buffer khi dùng và giải phóng khi đóng; không phải buffer xoay hoặc media.

SR model embedded và font Việt được giữ; không khởi tạo GIF/emoji/background image. AMP/Opus/AFE dùng chung không bị xóa nhầm theo tên codec. Các dependency media trực tiếp bị bỏ; dependency lời nói/màn hình được ghim phiên bản motorfix.1.

MEMORY-COMPARISON.json/RAM-BEFORE-AFTER.md được tạo từ ELF phát hành cũ và ELF build mới, báo DRAM/IRAM/PSRAM tĩnh, Flash APP thật. Runtime free/min/largest và stack trên robot chưa đo; cần log cùng tải. Không ghi số0 giả thay cho số đo chưa có.
