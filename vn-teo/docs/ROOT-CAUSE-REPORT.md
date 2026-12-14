# VOV1 reboot on 1.1.9

Matched released ELF SHA256 028e6033c87fa52bda5a4b181a7230608672c61c41559df19cc07766a29cefec. GNU addr2line decoded the addresses from the robot log.

| PC | Function | Location |
| --- | --- | --- |
| 0x421f6b3d | OpusResampler::GetOutputSamples | opus_resampler.cc:33 |
| 0x4200c519 | AudioService::PushMediaPcm | audio_service.cc:271 |
| 0x4202062c | Application::AddAudioData | application.cc:1081 |
| 0x420131b5 | Esp32Radio::PlayRadioStream | esp32_radio.cc:574 |
| 0x42013446 | Radio worker lambda | esp32_radio.cc:254 |
| 0x421c2b41 | execute_native_thread_routine | thread.cc:104 |
| 0x420087dc | pthread_task_func | pthread.c:241 |

The AAC decoder produced 48 kHz mono PCM. The log shows resampler initialization failed, then the media caller stored the rate and computed output samples with the failed resampler. The crash occurred inside that computation. The allocation or library error responsible for initialization failure was not exposed by the 1.1.9 log.

1.2.0 uses bounded fixed-point area conversion in the media path, retaining 24 kHz I2S and preserving sample phase between frames. No resampler handle is allocated. Invalid rates and oversized PCM fail before division. Media parks the native conversation transport and the power timer does not disable its I2S output. Any remaining physical audio dropouts require board testing.

The AFE callback could previously block the fetch task for 250 ms while MIC feed delivered a frame every 32 ms. The send path now drops and counts a frame immediately when the downstream queue is full. This removes one demonstrated backpressure path. It does not establish that every hardware AFE overflow came from that path.

## Motor v1.2.2

Ở v1.2.0, `allowed=0` lấy trực tiếp từ `MotionAllowed()`, vốn gộp nút GPIO38, latch dừng vật lý, media, góc servo khi bật bảo vệ, độ mới mẫu và ngưỡng khoảng cách. Log rút gọn không đủ xác định điều kiện con nào xảy ra. Trong vòng đọc cảm biến, bảo vệ còn gọi Stop ngay cả khi motor đã đứng, làm mất quyền của lượt STT đang hình thành. Bản Testing đọc bảo vệ từ timer motor khi có chuyển động, và báo lý do riêng tại lúc xét lệnh.

v1.2.0 chưa có lệnh mở khóa và parser chỉ nhận một bảng thời lượng cố định. v1.2.2 kiểm tra mở khóa sau xác thực lượt STT, trước kiểm tra khóa điều khiển. Lỗi PWM, bảo trì, mất phiên, latch dừng khẩn cấp và các liên động vật lý vẫn chặn. MCP xác nhận bằng trạng thái hiện tại và không tái phát lệnh chuyển động. Timer 10 ms giữ thời hạn, ramp và dead time.

## v1.2.4

v1.2.2 mặc định khóa thường và Session khóa lại. v1.2.4 mặc định sẵn sàng, ngắt phiên chỉ xóa lệnh và chuyển động. Khóa tay và chốt khẩn cấp tách riêng. Lệnh tốc độ áp vào bộ điều khiển qua STT, điều chỉnh PWM đang chạy và giữ deadline.

v1.2.3 cố định lượt chạy 450 ms và duty 40%. v1.2.4 lên lịch đo riêng, cập nhật trước liên tục khi xe chạy, thực hiện từng phép đo bên hông luân phiên khi đứng yên. Tốc độ chỉnh được nhưng phần áp dụng bị giới hạn bởi khoảng cách và tuổi mẫu. Không có số đo vật lý để chứng minh chạy đồng thời quan sát góc lệch là an toàn.

Khôi phục schema HLS/AAC và MP3 từ 4368f316. Bản này không chạy lightweight.py. Giữ thành phần AAC dùng chung, bỏ lệnh và tool radio. Cần xác minh nguồn HLS thực tế, tải tài nguyên và tính ổn định AFE trên robot.
