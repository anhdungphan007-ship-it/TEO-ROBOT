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

Lightweight removes the radio source and keeps the 1.2.0 checked PCM conversion and AFE downstream backpressure fix for music/conversation.

## Serial v1.2.0 và sửa đổi v1.2.1

- Dòng 546924 nhận đúng lệnh tiến nhưng từ chối với khóa bảo vệ. Dòng 602124 cho thấy “Mở khóa motor” chưa có trong grammar. Điều kiện cũ gộp các lỗi nút, phiên nghe, media, góc và khoảng cách nên chưa thể khẳng định bộ phận vật lý nào lỗi. Mở khóa giọng nói được kiểm tra theo lượt VAD, còn phép cho chuyển động kiểm tra cảm biến lại.
- Servo cập nhật góc logic trước khi LEDC báo thành công. Echo đánh dấu theo lúc đọc thay vì lúc phát TRIG. Sửa thứ tự cập nhật đặt PWM và loại mẫu trong khoảng ổn định servo. Motor dùng timer 0 các channel 0–3. Servo dùng timer 1 channel 4, GPIO21. Cần đo xung tại chân để xác nhận phần cứng.
- AFE đầy liên tục sau phút 9:28. Bản cũ dùng khóa đợi ở callback fetch và cho phép Feed đến muộn sau Stop. Bỏ chờ khóa encode cho callback AFE, đặt lại epoch khi dừng, ưu tiên task fetch và lọc khung VAD báo im lặng. MQTT goodbye trong log là sự kiện từ phía máy chủ, chưa phải bằng chứng lỗi I2S hay reboot.
- Dòng 763874 chọn nội dung sách rồi kết thúc với 0 byte PCM. Bản mới siết tìm kiếm nguồn dự phòng theo bộ sưu tập nhạc và tiêu đề, xử lý đóng stream trước PCM. Host không tái hiện hoàn chỉnh nguồn mạng đã trả 0 byte.
- Resolver SoundCloud cấu hình qua biến repo công khai `TEO_SOUNDCLOUD_RESOLVER`, với HTTPS và OAuth xử lý ở máy chủ. GET nhận `q` UTF-8 percent-encoded và `index` từ 0. Kết quả cần JSON `title`, `format: mp3`, `stream_url` HTTPS phát hợp lệ. Chỉ gửi URL có quyền phát và định dạng thiết bị hỗ trợ. Không đưa client secret hoặc access token vào firmware.
