# TÈO v1.2.5 — Display & Smart Sensor — TESTING

Nền chính xác: v1.2.2-motorfix.1, nhánh feature/v1.2.2-motor-fix, commit7a21098b24fc232345e31b0ee3a13bc73887dfc7. Không kế thừa1.2.3/1.2.4. Chưa chuyển Stable trước xác nhận thiết bị thật của chủ robot.

- TFT cố định160×128 ngang; swapXY phần cứng, mirrorX=true/mirrorY=false, offset0/0 theo panel đang chạy. Bỏ xoay động và giá trị xoay cũ trong NVS; không cấp framebuffer để xoay. Một dòng chữ Việt/Anh; hình mắt/miệng bằng LVGL rectangles, mắt theo góc servo đã yêu cầu, chớp không đều; trạng thái chờ/nghe/nghĩ/nói/vui/ngủ/di chuyển/vật cản/mất kết nối. Miệng lấy PCM I2S đã nhận, ngừng khi âm lượng0. Không có phản hồi góc servo hoặc xác nhận âm thanh vật lý.
- HC-SR04 mặc định bật, bảo vệ bật; servo90° lúc boot. Tác vụ phần cứng hiện có đo200ms khi đứng yên,60ms khi di chuyển; ECHO có cửa sổ30ms, tuổi dữ liệu tối đa350ms, servo chờ ổn định200ms. Trung vị3 mẫu cho hiển thị; mẫu gần hợp lệ≤10cm được dùng ngay để dừng, không bị trung bình che đi.
- Đường thông thoáng>10cm liên tục1giây mới gỡ riêng khóa vật cản và báo sẵn sàng một lần. Không phát lại lệnh cũ, không xóa emergency/lỗi/nút. Mất ECHO hoặc tắt cảm biến vẫn chặn motor. Không tự lái.
- Chào tự động một lần/boot qua listen/detect text của Xiaozhi, dùng số đo thực lúc gửi; có thông báo bị chặn/chưa đo được. Gửi thành công chưa chứng minh máy chủ TTS hoặc loa đã phát; có log xác nhận TTS/no-TTS. Offline: chữ và âm báo ngắn sẵn có. Không thêm TTS offline hoặc task chào.
- Bỏ player nhạc/Archive/SoundCloud/radio/SD, MCP media, task điều khiển media, nguồn tải và các buffer/decoder media. Giữ MIC/AFE/Opus/TTS/DAC/âm lượng/âm hệ thống. Ghim đúng các phiên bản thư viện lời nói/màn hình của motorfix.1; không sửa repository TEO-MCP-SERVER.
- Giữ motor500Hz/10bit,40/75/100%, MCP tự nhiên, thời gian/liên tục, đổi tốc độ khi chạy, Serial diagnostics, đảo chiều và dừng offline. Chỉ thêm hai hàm đọc trạng thái phục vụ cảm biến/hiển thị; policy motor giữ nguyên byte-for-byte.

USB APP-only, bảng6MB/bootloader/NVS/Wi-Fi/Xiaozhi giữ nguyên. Không thêm OTA. Chỉ dùng APP ở slot đang hoạt động theo FLASH-INSTRUCTIONS/FLASH-OFFSETS. Không Erase Flash.

Kiểm thử host/HAL và nguồn được ghi BUILD-REPORT; SRAM/IRAM/PSRAM tĩnh so sánh ELF thật của hai bản. Heap runtime/PSRAM khi hội thoại, hướng lắp màn hình/servo, ECHO thật, phanh ở tốc độ cao, giọng chào và âm thanh vẫn cần kiểm thử robot. Ngưỡng10cm không bảo đảm dừng trước va chạm.
