# Kiểm thử v2.0.2
Phần mềm: C++ host với HAL giả lập (không phải ESP32 thật), kiểm tra nguồn đã sinh và điều kiện đóng gói trên CI. Kết quả thực của CI xem BUILD-REPORT.json và GitHub Actions.
- PinUnique, PWM bốn chân, đảo chiều/deadline/STOP/emergency, lỗi LEDC, Serial/MCP, STT/VAD/echo và chống replay.
- Navigator: 30–47/10cm, 3 hướng, hai chiều xoay, verify, wait/recovery, ECHO invalid/stale, hủy nhiệm vụ khi STOP; có reverse có điều kiện và giới hạn.
- AFE: kiểm thử logic Feed/Start/Stop lấy trực tiếp từ mã được patch, kiểm tra source fetch và generation; không chạy DSP thật.
- Không gửi notice qua Detect/maintenance; kiểm tra hợp đồng nguồn các phần audio khác.
- CI xác minh app header, chip, version, partition, bootloader, NVS, SHA và kiểm tra symbols.
Chưa kiểm thử robot thật: chiều servo lắp, khoảng trống thân, quãng phanh, duty đọc lại hardware, nhiễu motor, AFE ringbuffer, TTS/giọng nói, RAM soak. Không chứng nhận Stable.

## Bổ sung
Host C++ kiểm tra PIN, phiên đơn, parser, 13 mức PWM, lease hết hạn/nhả, emergency, tự hành độc lập, reverse cap và mất ECHO; Node kiểm tra cú pháp UI. Không thay thế thử điện thoại thực, nguồn servo, phanh và RAM runtime.
