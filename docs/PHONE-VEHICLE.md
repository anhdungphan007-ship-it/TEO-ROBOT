# Tèo AI Phone v0.1.1 — điều khiển xe

Tích hợp vào applicationId `vn.teorobot.phone`, giữ Vault, device/client IDs và ghép Tiểu Trí. Mic và loa đều trên điện thoại. Khi chọn Nói lệnh xe, ngắt phiên Tiểu Trí để giải phóng mic/loa. Bấm Kết nối Tiểu Trí để trở lại hội thoại.

Trong mục 4, nhập IP riêng dạng `http://192.168.x.x` và token Dashboard ESP32, bấm Lưu cấu hình. Token này lưu trong Vault mã hóa, không gửi cho AI. Điện thoại và ESP32 phải cùng mạng LAN. HTTP LAN không mã hóa; chỉ dùng mạng Wi-Fi tin cậy. Client AI vẫn yêu cầu HTTPS/WSS, client xe không theo redirect và chỉ cho địa chỉ IPv4 riêng trực tiếp.

Bấm Nói lệnh xe, cấp quyền mic, nói một lệnh: Tèo ơi tiến lên/lùi lại/quay trái/quay phải/dừng xe/bật đèn/tắt đèn. Có nút tương ứng. Chỉ nhận danh sách đóng, từ chối phủ định và câu ghép. Không có nghe liên tục/wake word offline. Dịch vụ speech Android có thể cần Internet. Khi ESP32 trả `ok=true`, loa chỉ xác nhận đã nhận lệnh, không xác nhận xe thực sự di chuyển.

Mỗi di chuyển là xung 200 ms, không tự lặp, không cần kéo dài bằng heartbeat. Dừng ưu tiên, hủy yêu cầu cũ và dùng STOP latch firmware; sau đó cần mở lại bằng Dashboard. Ra nền dừng nhận giọng nói, tắt TTS và gửi STOP nếu có cấu hình hợp lệ; mất mạng dựa vào thời lượng lệnh/watchdog firmware. Không có chức năng tự arm, sửa GPIO hoặc flash.

Cần firmware xe v0.3.0 có `/api/vehicle`, xác nhận dây/nguồn và mở đầu ra bằng Dashboard. Firmware v0.2.x hội thoại cũ không có endpoint này. Đèn nhóm 0 ở 30%, chỉ hoạt động sau khi được cấu hình và mở khóa đúng trên Dashboard. Không sửa firmware hoặc cấu hình NVS trong bản sửa app này.

Đã chạy 28 ca kiểm thử parser/giới hạn IP bằng JVM trên host, dùng chính phương thức production: PASS. Kiểm thử bổ sung: JUnit nhận dạng tiếng Việt, từ chối câu nguy hiểm/không rõ và giới hạn IP LAN. Chưa build APK, chưa chạy JUnit Android hoặc thử mic/loa/xe thật trong môi trường hiện tại. Cần dùng cùng khóa ký hiện có để APK cài đè. Không công bố APK đã sẵn sàng khi chưa build và xác minh chữ ký.
