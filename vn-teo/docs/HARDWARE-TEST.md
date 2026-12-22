# Danh sách kiểm thử thiết bị thật — CHƯA THỰC HIỆN

- Boot: xác nhận1.2.5,Flash16MB/PSRAM8MB; motor không tự chạy; servo xuất PWM giữa90°. HC mặc định đo không cần gọi tool. Rút ECHO, để ECHO LOW/HIGH hoặc khoảng cách ngoài vùng: phải bị chặn.
- TFT: kiểm tra bốn cạnh/góc160×128, hướng chữ ngang, không thiếu hàng/cột. GPIO/offset theo panel cũ; chiều vật lý chỉ xác nhận khi nhìn robot. Mắt chớp, vui/ngủ/nghe/nghĩ/nói; servo30/90/150 làm mắt trái/giữa/phải theo cách lắp thực. Nếu cơ khí ngược phải báo lại, không giả định đã xác minh. Miệng theo tiếng TTS, âm lượng0 không nhấp nháy theo dữ liệu không nghe được. Chữ Việt/Anh chỉ một dòng chạy phải→trái.
- Vật cản: ở từng cấp40/75/100%, kiểm tra chặn tại≤10cm; mẫu gần phải dừng ngay không chờ trung vị. Nguồn motor riêng GND chung, kê bánh trước. Chỉ sau khi đo quãng phanh ở cấp thấp mới thử nhanh trong khu vực trống. 10cm không bảo đảm tránh va chạm.
- Bỏ vật cản: giữ>10cm hợp lệ liên tục1giây, báo sẵn sàng một lần; motor vẫn0, không tiếp tục lệnh trước. Chèn mất ECHO giữa1giây thì phải tính lại từ đầu. Thử khi emergency/nút đang giữ/lỗi LEDC: thông thoáng không được tự xóa những khóa đó.
- Servo: boot90°, kiểm tra trái/phải thực, scan rồi vềgiữa; khi đầu nhìn lệch/chưa ổn định thì motor chặn. Chưa có cảm biến phản hồi góc.
- Nút38: nhấn khi đang chạy dừng ngay offline; nhấn ngắn ngắt AI và nghe; giữ2giây dừng motor/hội thoại, thả nút không tự chạy lại. Muốn xóa emergency dùng thao tác rõ ràng kế thừa motorfix.1.
- Chào: Wi-Fi/Xiaozhi Online và không có lượt nói của người dùng; lời chào lấy số đo thật. Khởi động bị chặn/chưa đo được phải nói đúng tình trạng. Wi-Fi reconnect không phát lời chào lại. Server bỏ qua listen/detect text: log no-TTS, không coi là đã chào bằng loa. Offline có chữ/bíp ngắn, cảm biến vẫn bảo vệ.
- Motor: thử riêng trái/phải và cả4bánh,3cấp tốc độ, thay tốc khi chạy, chạy có thời gian/liên tục,dừng/đảo chiều/MCP/Serial/mất mạng. Bảo vệ cảm biến luôn ưu tiên.
- Hội thoại:10 lượt ngắn,5 lượt dài,30phút liên tục, MIC/DAC/âm lượng/bíp hệ thống. Theo dõi AFE Full/Empty, watchdog/LEDC/reset; không coi host pass là robot đã pass.
- Bộ nhớ: TEO_RAM_STATUS/TEO_TASK_STATUS tại boot,sau10phút/sau30phút; ghi internal free/min/largest,PSRAM,DMA,stack_min, so với motorfix.1 cùng tải. Báo cáo runtime hiện chưa có số đo thật.
- Media: danh sách MCP không có music/radio/media; task list không có teo_media_control,player/decoder/radio/download/FFT. Cloud TEO-MCP-SERVER bên ngoài không được firmware này chỉnh sửa.

Chỉ sau xác nhận kiểm thử đạt của chủ robot mới cân nhắc Stable. Không tự nâng Stable.
