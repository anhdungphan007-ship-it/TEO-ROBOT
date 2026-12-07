# Kiểm thử thực tế — chưa được thực hiện bởi CI

1. Motor ngắt nguồn: reset, xem1.1.4,16MB/8MB, Wi-Fi/Xiaozhi; không có xung tự chạy. Đợi >90giây, lỗi Internet không gây reset; giữ log uptime5phút.
2. Nút38: bấm/thả nghe, khi AI nói bấm ngắt; giữ2giây dừng hội thoại. Motor có nguồn thì kê bánh, nhấn bất kỳ phải dừng ngay offline.
3. MIC: test ghiâm, nói tiếng Việt, xem gain/clip/RMS; nghe WAV thực. Testtone1000Hz với âm lượng nhỏ, nghe loa; không suy kết từ I2S counter.
4. Motor: kê bánh; “thử motor trái”, “thử motor phải”200ms20%; kiểm tra chiều. Tiến/lùi/trái/phải, “đặt tốc độ20phần trăm”, dừng, mất Wi-Fi/phiên. Log phải phân biệt PWM và bánh quay. Có lỗi/nguồn yếu thì ngừng, không tăng PWM để che lỗi.
5. Cảm biến: đấu ECHO qua chia áp, nguồnservo5V riêng/GNDchung. Bật self.sensor.enable, đặt vật10/30/100cm, rútECHO thì báokhôngtínhiệu và cấmtiến khi guardbật. Quétservo30/90/150, khôngcho quét khi bánhchạy. Không có chếđộ tự lái.
6. Radio: yêu cầu VOV1/2/3; xem HTTP/decoder/PCM counter và nghe60giây. Nhấn nút pause/nghe, phát tiếp, dừng. MP3 chỉ nguồnpublic-domain khả dụng; kiểm tra tiêuđềTFT. Rút mạng: báo lỗi, không reboot.
7. OTA: xác nhận UPS đủ nguồn; motor/media dừng; check mới sau90giây/30phút/giọngnói. Thửmanifest saiRSA/SHA/size/hardware/version bị từchối, mấtmạng khôngreset; khôngghi bootloader/table/NVS. Chỉ thửrollback cóbảnAPPcũ tốt trongslotkia và nạpphục hồi sẵn. Không chủđộngcắtnguồn khi chưa sẵn sàngphục hồi.
8. Chụp/ghi log các kết quả thật; CI không kiểm chứng thao tác vật lý hay chốngvọng. WakewordofflineVN/AEC chưa có: dùng nút38.
