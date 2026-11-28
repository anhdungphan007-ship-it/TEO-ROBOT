# Phạm vi v0.3.1 — yêu cầu đầy đủ của người dùng
- GitHub-hosted Ubuntu, workflow_dispatch; không ASUS/self-hosted, không yêu cầu cài phần mềm trên laptop. Gộp firmware và Android trước build; tối đa hai lượt pipeline.
- Giữ GPIO1/2 sau, GPIO10/42 trước, phân vùng/NVS, khóa OTA và khóa ký APK. Motor đã được người dùng xác nhận chạy qua app. Không tự arm; mặc định voice200ms, rear≤3s, front voice≤200ms. Giữ STOP/ramp/dead time/heartbeat và khóa đèn chưa xác nhận.
- Tích hợp MCP trong Android bằng mic/loa điện thoại. Tool trả kết quả API thật; có consent gate và chống lặp. Không thêm GPIO/phần cứng tương lai.
- OTA phải nhận được từ 0.3.0-diag1 bằng manifest số phiên bản0.3.1 và khóa ký cũ, không Erase Flash. Không công bố Release trước khi firmware, APK, kiểm thử và certificate đều qua. Phân biệt rõ CI và thử phần cứng/máy chủ thực.

# Phạm vi hiện tại: TÈO v0.3.0 — yêu cầu người dùng 28/11/2026
- Yêu cầu mới nhất 28/11/2026: sửa và build firmware trên GitHub Ubuntu để người dùng tải binary và tự nạp bằng tool. Cho phép workflow_dispatch Ubuntu một board, tối đa hai lần build; không yêu cầu Python/helper ASUS cho luồng này. Không đổi EMR/Voice Trigger hoặc runner của chúng.
- Chỉ cơ cấu rear-drive/front-rotate: GPIO1/2 motor sau, GPIO10/42 motor trước. Không dùng differential drive cho xe thật.
- GPIO/LEDC thật chỉ ở vehicle_service.cpp, không chạy trước xác nhận. Mỗi reset/config/mất Wi-Fi/OTA đều khóa, không tự khôi phục chuyển động.
- Mặc định 30%, cap50%, front200ms (50–500ms), dead time đảo chiều150ms, heartbeat450ms, lệnh chạy tối đa3s. STOP latch ưu tiên.
- LED mặc định pin -1 và khóa; GPIO4/5 chỉ đề xuất, phải kiểm tra xung đột và xác nhận điện áp/cực/hạn dòng.
- AI không được arm/reset/config GPIO. MCP endpoint LAN không đồng nghĩa đã tích hợp vào Xiaozhi; client hiện tại tách ở Android, không sửa pairing tùy tiện.
- Không flash thay một image Xiaozhi khác nguồn trước khi backup/nhận diện. Không erase toàn Flash/NVS. Không phát hành v0.3.0 final trước kiểm thử phần cứng.
- Helper ASUS chỉ loopback có token+Origin, hành động cố định. Không thêm shell tùy ý; không log/upload dump chứa thông tin riêng.

## Quy định nền tảng từ giai đoạn v0.1.0 (áp dụng khi không mâu thuẫn phạm vi trên)

# ROBOT TEO
- Ưu tiên tiết kiệm token; chỉ đọc mã liên quan, không rà soát toàn bộ nhiều lần.
- Sửa từng phần, không viết lại file nếu không cần. Gộp thay đổi trước build.
- Dùng thư viện hiện có. Giữ upstream MIT và commit đã ghim. Không tự chạy workflow upstream.
- Chỉ ESP32-S3 N16R8; không tùy tiện gán GPIO, đặc biệt chân Flash/PSRAM/USB/boot.
- v0.1.0 headless: không khởi tạo motor/mic/loa/LCD/LiDAR/IMU khi chưa có sơ đồ và driver.
- Motor chỉ mô phỏng; lệnh dừng ưu tiên. Mất lệnh phải tự dừng. Phần cứng an toàn chưa xác minh thì không chạy thật.
- Ưu tiên robot độc lập; Internet chỉ dành AI hội thoại và đồng bộ thời gian.
- Giữ tương thích schema NVS, bản đồ và OTA; không xóa NVS tự động.
- Giữ khóa công khai OTA. Khóa riêng chỉ Actions Secrets, không commit/in log/firmware.
- Chỉ workflow_dispatch Ubuntu, một board, timeout 20 phút, không tự build mỗi commit.
- Không Artifacts. Không cache Actions khi storage gần đầy; ưu tiên image ESP-IDF cố định, không tải lại toolchain từ đầu.
- Không tự nâng gói/phát sinh phí. Kiểm tra ngân sách; tối đa hai lần build trong nhiệm vụ, sau đó báo lỗi.
- Không chạm EMR/Voice Trigger/ASUS-EMR. ASUS chỉ tài liệu ở giai đoạn này.
- Phân biệt kiểm thử host, build firmware và kiểm thử phần cứng. Không tuyên bố ổn định phần cứng khi chưa thử.

