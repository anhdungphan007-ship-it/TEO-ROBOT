# v2.0.1 – kiểm thử trước build
Host C++17 -Wall -Wextra -Werror: motor policy, mock-HAL driver, LEDC fault, auto state/driver, sensor stale/ECHO, web parser/pairing/order/450 ms lease, face PCM, audio/OTA policy. Không phải kiểm thử ESP32 thật.
CI: chuẩn bị pinned upstream, kiểm tra source contract audio, GPIO, link và phân vùng, tạo APP-only/SHA256/static memory comparison. Kết quả CI chỉ có sau workflow; chưa xác nhận.
Device: chưa đo chuyển động, servo, quãng phanh, độ trễ hội thoại, Chrome trên hardware hoặc RAM runtime. TEO_RAM_STATUS trước/sau mở web và hội thoại 10/30 phút; kiểm tra STOP/nhả/mất mạng với bánh nâng khỏi đất.
