# Điều khiển motor qua Xiaozhi

Dùng các câu rõ ý định như “chạy tới”, “de xe”, “xoay trái”, “quay sang phải”, “tăng tốc”, “chạy chậm lại” và “dừng lại”. Có thể yêu cầu “tiến 3 giây, sau đó quay trái 1 giây rồi dừng”. Các bước trước bước cuối cần thời gian rõ ràng. Quãng chạy và góc quay thực tế cần quan sát vì robot chưa có encoder.

“Chạy thêm 5 giây” gia hạn một lệnh chạy online còn hiệu lực và có thời hạn. “Làm lại như vừa rồi” dùng lại lệnh hướng gần nhất trong cùng phiên nếu motor đã dừng và mọi điều kiện an toàn còn đủ. “Dừng khẩn cấp” giữ chốt an toàn đến khi thao tác nút vật lý theo cơ chế hiện có.

Firmware xác nhận chấp nhận lệnh, và chỉ báo PWM thực tế khi PWM đã được xuất. Việc Xiaozhi chọn đúng tham số MCP cần kiểm tra trên tài khoản và robot thật.
