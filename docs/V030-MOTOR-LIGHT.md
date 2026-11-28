# TÈO v0.3.0 — bản nguồn chờ build và kiểm thử ASUS

**Chưa build firmware v0.3.0, chưa nạp USB, chưa thử motor/đèn hoặc MCP với Xiaozhi thật. Không có Release v0.3.0 chính thức.** Không dùng GitHub-hosted runner cho nhiệm vụ này. Host tests không chứng minh xe chạy an toàn.

## Cơ cấu xe và phạm vi

Motor A phía sau điều khiển tiến/lùi. Motor B phía trước xoay cả cụm bánh theo hai chiều và có thể gây lật; không coi hai motor này là trái/phải differential drive. Không có tự hành, ước lượng khoảng cách/góc hay nhào lộn tự động. Lab bốn bánh cũ vẫn chỉ mô phỏng và tách khỏi đầu ra xe thật.

Thêm component độc lập `components/vehicle`: quản lý rear/front, ramp, đổi chiều, heartbeat, phiên điều khiển, STOP và đèn. `main/vehicle_service.cpp` là nơi duy nhất có adapter GPIO/LEDC thật. Các module cảm biến/bản đồ cũ không được quyền ghi GPIO motor.

## GPIO và dây

| Hệ thống | Chân | GPIO/nguồn | Trạng thái |
|---|---|---|---|
| Driver 1 | INT1 | GPIO1 | Motor A: hướng dương/PWM |
| Driver 1 | INT2 | GPIO2 | Motor A: hướng âm/PWM |
| Driver 1 | MOTOR-A | Hai dây motor sau | Chưa kiểm chứng chiều thực |
| Driver 1 | INT3 | GPIO10 | Motor B: hướng dương/PWM |
| Driver 1 | INT4 | GPIO42 | Motor B: hướng âm/PWM |
| Driver 1 | MOTOR-B | Hai dây motor trước | Chưa kiểm chứng chiều thực |
| Driver 1 | V+ / V− | Pin motor phù hợp / GND chung | Không lấy dòng motor từ 3V3/USB ESP32 |
| Driver 2 | INT1 | GPIO4 đề xuất, mặc định **-1/chưa gán** | Nhóm đèn 1 PWM, chỉ cho phép sau kiểm tra |
| Driver 2 | INT2 | GND chung | Cố định chiều điện áp, không đảo cực |
| Driver 2 | MOTOR-A | +/− nhóm đèn 1, có hạn dòng | Đo chiều áp trước khi nối LED |
| Driver 2 | INT3 | GPIO5 đề xuất, mặc định **-1/chưa gán** | Nhóm đèn 2, độc lập nhóm 1 |
| Driver 2 | INT4 | GND chung nếu dùng nhóm 2 | Không để trôi |
| Driver 2 | MOTOR-B | +/− nhóm đèn 2, có hạn dòng | Chưa kiểm chứng |
| Driver 2 | V+ / V− | Nguồn đúng định mức đèn / GND chung | Không mặc định điện áp pin xe phù hợp LED |
| ESP32 | Cổng COM USB | Nguồn/USB từ ASUS khi nạp | Rút sạc dự phòng trước khi nối máy; chưa xác minh khả năng dùng hai nguồn USB đồng thời |
| TCRT5000 ×2, IMU, HC-SR04, servo, encoder, TFT, mic, DAC | Chưa xác định model/pin/bus thực | **Chưa gán** | Không dùng tùy tiện các chân dự kiến này |

GPIO4/5 là đề xuất, không phải dây đã được xác nhận. Chưa có sơ đồ chính xác của mic/DAC/TFT đã đấu trên xe; mã nguồn hiện tại dùng điện thoại cho hội thoại, không có adapter âm thanh I2S trong firmware. Khi mở đầu ra, phần mềm kiểm tra xung đột với các chân đã lưu trong cấu hình Lab (mic, speaker, TFT, sensor...). Nếu trùng sẽ từ chối và báo GPIO cùng tên thiết bị, không tự đổi dây.

Không tự gán toàn bộ phụ kiện tương lai vì chưa biết kiểu màn hình, các kênh ra TCRT và số encoder. Khi có model cụ thể mới chốt bus I2C/SPI/I2S và bảng chân; số chân hữu dụng S3 N16R8 có giới hạn. GPIO26–37 dành Flash/PSRAM theo thiết kế module, USB19/20, UART43/44 và các chân boot/strapping không dùng tùy ý. PWM dành timer LEDC2/3 và channel0–5; cần kiểm tra lại nếu tích hợp driver màn hình/âm thanh mới dùng LEDC.

## Điều khiển và an toàn

- Boot/reset: motor và đèn đều khóa. Không lưu trạng thái armed, vận tốc, heartbeat hoặc lệnh chạy vào NVS. Chỉ lưu cấu hình vào key riêng `vehicle_v3`; không xóa Wi-Fi/token/lịch/bản đồ.
- Người dùng phải xác nhận đúng dây và kê bánh trên Web mới mở motor. AI không có quyền arm/reset/config GPIO.
- Tốc độ mặc định 30%, tối đa 50%. Ramp 5 điểm phần trăm mỗi 20 ms, nhưng STOP/thả nút/timeout cắt mục tiêu và đầu ra ngay.
- Khi đảo chiều, giảm về 0 và đợi ít nhất 150 ms trước chiều ngược. Khoảng dừng này vẫn được giữ nếu có STOP xen giữa, trước khi mở lại.
- Motor trước chạy tối đa theo xung cấu hình: mặc định 200 ms, phạm vi 50–500 ms. Không có giữ góc hay cảm biến góc; không gọi lệnh trái/phải là đã quay đúng góc.
- Mọi lần chạy rear có giới hạn 1–3000 ms, kể cả khi giữ nút lâu. Muốn chạy tiếp phải có lệnh mới. Cần heartbeat cùng phiên mỗi ~120 ms; quá 450 ms thì dừng. Lệnh có thời lượng không bỏ qua heartbeat.
- Điện thoại có thể giành quyền từ voice; voice không được giành quyền của điện thoại. Hai điện thoại không giành nhau khi đang chạy. STOP từ bất kỳ nguồn xác thực nào luôn khóa khẩn cấp.
- Sequence được giữ theo phiên để chặn lệnh trước đó đến sau khi thả nút. Tối đa 16 phiên điều khiển trong một lần boot; quá giới hạn thì dừng và cần khởi động lại khi an toàn.
- Tab ẩn/blur/pagehide/pointerup/pointercancel gửi release; mất mạng vẫn có deadman ở ESP32. STOP đỏ là khóa, thả nút chỉ dừng phiên đang giữ quyền. HTTP server bận có thể làm STOP qua mạng chậm; task riêng vẫn dừng theo heartbeat, không thay thế nút ngắt nguồn vật lý.
- Mất Wi-Fi, cập nhật OTA hoặc lỗi ghi PWM: khóa đầu ra và không tự chạy lại. Task điều khiển an toàn chạy riêng và được watchdog giám sát; không mở đầu ra nếu task không tạo được.
- Đèn chỉ dùng cực cố định: mỗi nhóm một GPIO PWM vào INT1/INT3, INT2/INT4 nối GND. Cần xác nhận điện áp, cực và hạn dòng. Chế độ auto khi di chuyển/TTS chỉ có tác dụng sau khi đã mở khóa đèn.
- Việc khóa bằng phần mềm không bảo đảm driver có đầu vào trôi trong giai đoạn ROM/reset. Cần kiểm tra đặc tính driver thực, cân nhắc pull-down ~10 kΩ cho INT1–4 và ngắt pin motor khi nạp/khởi động thử. Không tự giả định board “L298N Mini” là IC cụ thể.

## Dashboard

Mục mới **Xe & Đèn**: nút giữ tiến/lùi, xung xoay trước, STOP, tốc độ riêng, thời gian xung, đảo chiều, cấu hình phối hợp sau hiệu chuẩn, hai nhóm đèn, các xác nhận arm và trạng thái PWM/owner/reason.

`/api/vehicle` GET/POST dùng cùng token quản trị hiện có. `/api/mcp` là endpoint JSON-RPC MCP nội bộ, cùng yêu cầu token. Không mở cổng ra Internet; AI chỉ có công cụ danh sách đóng. Không dùng token Dashboard làm token máy chủ Xiaozhi.

Bàn phím giọng nói Android có thể điền vào ô lệnh tiếng Việt rồi bấm gửi, nhưng đó là gửi văn bản qua Web, không phải wake word offline hay MCP Xiaozhi đã kiểm thử. HTTP LAN thường không cấp mic Web; không khẳng định trình duyệt nghe liên tục được.

## Kiểm thử đã thực hiện

- Host C++ với `-Wall -Wextra -Werror`: boot/arm gates, cap/ramp, đảo chiều và dead time, replay/release trước request cũ, heartbeat, front pulse, mất Wi-Fi, ưu tiên nguồn, STOP latch, đảo chiều phần mềm, hai nhóm đèn, khóa OTA, từ chối GPIO tự do.
- Python: giải mã phân vùng/phiên bản từ backup giả lập, CRC OTA metadata, che token/password trong log, xác nhận nguồn/kê bánh, HTTP helper bắt buộc token + Origin cùng loopback và từ chối lệnh tùy ý.
- Cú pháp JS của Dashboard/helper: kiểm tra riêng; cần xem thực tế trên điện thoại sau build.

## Chưa kiểm chứng

Toolchain ASUS/COM thực, compile ESP32, số Flash/PSRAM thực sau nạp, boot 0.3.0, Web thực, xung điện/chiều motor, 50% có đủ mô-men hay quá tải, phản ứng thả tay/STOP trên Wi-Fi thực, điện áp LED, tương thích driver PWM, tích hợp MCP vào client Xiaozhi đang dùng. Không có thông tin IP hiện tại được xác minh. Không phát hành bản final trước khi các phần này được kiểm thử với người dùng.
