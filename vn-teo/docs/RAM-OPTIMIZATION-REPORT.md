# RAM và Flash v1.1.9

v1.1.3 là mốc hội thoại ưu tiên. v1.1.6 bổ sung ổn định và chẩn đoán nhưng media abort khi kiểm tra RAM. v1.1.7 đổi nhánh abort thành từ chối. v1.1.8 đợi ứng dụng tạm ngừng trước khi đo lại; log từ 42.771 lên 55.343 byte vẫn dưới ngưỡng.

Bản USB bỏ worker TeoOTA với stack yêu cầu 10.240 byte. Serial giữ task 4.096 byte cho chẩn đoán phần cứng. 10.240 byte là chênh lệch stack yêu cầu từ mã nguồn, chưa phải số RAM đo được. RSA, client GitHub, bộ kiểm tra/cài đặt, máy chủ upload LAN và MCP OTA được loại khỏi firmware. Bản provisioning Xiaozhi giữ kích hoạt, MQTT, WebSocket và ghi nhận sức khỏe boot. HTTPS phục vụ media và hội thoại vẫn cần thiết.

BUILD-REPORT.json ghi chênh lệch APP BIN với đúng bản v1.1.8. Đo RAM nội, khối lớn nhất, PSRAM, stack minimum khi nghe, nói, trước/sau phát và sau khi lặp chuyển chế độ trên cùng robot. Mục tiêu 80 KiB và rò rỉ bộ nhớ chưa được xác nhận. Giữ dự trữ DMA và ngưỡng media cho tới khi có số đo trên thiết bị.
