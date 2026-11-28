# MCP điều khiển xe — ranh giới tích hợp

Mã nguồn hiện tại trên GitHub không có kết nối Xiaozhi chạy trực tiếp trong ESP32. Hội thoại tiêu chuẩn của repo nằm trong ứng dụng Android `phone/`; Client hiện quảng bá `features.mcp=false` và bỏ qua lệnh MCP/IoT. Bản nâng cấp này **không thay APK, không thay token AI hoặc device/client IDs**, nên giữ luồng hội thoại cũ. Không tuyên bố câu nói đã chạy motor chỉ vì HTTP endpoint được viết.

Firmware mới cung cấp `/api/mcp`, nhận JSON-RPC 2.0 `initialize`, `tools/list`, `tools/call`, qua HTTP LAN có `X-TEO-Token`. Công cụ duy nhất `self.vehicle.command` có danh sách action đóng; không có công cụ ghi GPIO, arm, thay dây hoặc mở khóa an toàn từ AI. Kết quả `isError=true` khi điều khiển bị từ chối; khi thành công chỉ xác nhận lệnh/đầu ra, không xác nhận góc hay khoảng cách.

Để Xiaozhi sử dụng được endpoint LAN cần một cầu nối trong client thực đang kết nối với server, hoặc tích hợp vào firmware Xiaozhi thật nếu firmware đang chạy khác nguồn repo. Server Internet không tự gọi được 192.168.x.x. Trước khi flash, phải nhận diện image đang chạy và cấu hình local ASUS để chọn điểm tích hợp đúng; không thay một firmware AI khác bằng firmware headless rồi nói đã giữ AI.

Cầu nối tương thích cần:

1. Lấy `tools/list` từ endpoint LAN, hợp nhất với tools của client, bật feature MCP đúng giao thức Xiaozhi. Không gửi token Dashboard ra cloud.
2. Chỉ chuyển `tools/call` đúng tên. Cầu nối giữ session UUID riêng và sequence tăng, tự chèn chúng vào arguments, không để LLM tùy ý đổi owner/phiên. Không cho phép action arm/reset/config từ cloud.
3. Khi có lệnh motor, gửi heartbeat cùng phiên mỗi 120 ms trong thời lượng đã được ESP32 chấp nhận, tối đa 3 giây; dừng heartbeat sau thời lượng. Không tự gửi lại drive để kéo dài hành trình.
4. Mất WebSocket, background, mất LAN hoặc lỗi MCP: gửi disconnect/stop và ngừng heartbeat. Điện thoại vẫn được quyền ưu tiên; STOP luôn hợp lệ.
5. Khi TTS bắt đầu: báo `speaking active=true` mỗi ~500 ms; khi kết thúc/lỗi: báo false. Trạng thái speaking tự hết sau 1 giây nếu không còn cập nhật; chỉ nhấp nháy khi người dùng đã mở đèn và bật tùy chọn.
6. Chuyển nguyên kết quả MCP/isError trở lại server; không nói “đã chạy” nếu endpoint lỗi. Không suy ra xe đã quay đúng góc/đi đúng quãng đường.

Ví dụ sau khi cầu nối đã được cấu hình đúng và motor đã arm thủ công:

```json
{"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"self.vehicle.command","arguments":{"action":"drive","rear":1,"front":0,"duration_ms":3000,"session":"local-bridge-uuid","sequence":1}}}
```

Các câu mục tiêu: Tèo ơi tiến lên/lùi lại/quay trái/quay phải/chạy nhanh lên/chạy chậm lại/tiến trong 3 giây/dừng lại/xoay cụm bánh trước/bật đèn/tắt đèn/bật đèn sáng hơn/giảm độ sáng/nhấp nháy đèn/vừa chạy vừa bật đèn. Parser văn bản chỉ là đường kiểm thử danh sách đóng; diễn đạt tự nhiên do Xiaozhi chọn tool tương ứng sau tích hợp. Chưa có model wake word “Tèo ơi” trên ESP32.
