# OTA repo Private — blocker triển khai

Chủ robot xác nhận chưa có server/domain HTTPS. Vì vậy v1.1.1 có client kiểm tra tự động khi khởi động/mỗi30phút, kiểm chữ ký và cài slot dự phòng, nhưng **chưa thể tải từ GitHub Releases Private trên thiết bị thật**. Firmware báo nguồn riêng chưa cấu hình, không giả báo đã có bản mới hoặc cập nhật thành công. Không có PAT trong BIN, không đổi repo Public, không tự phát sinh phí hosting.

`distribution/native_relay.py` dùng `distribution/relay.py` có sẵn: GitHub App Contents:read giới hạn đúng repo; private key và token GitHub chỉ ở server. Khóa thiết bị riêng có thể thu hồi chỉ cho đọc manifest và app đã phát hành. Relay bind127.0.0.1:8088; đặt sau reverse proxy HTTPS/chứng chỉ CA hợp lệ. Không public raw HTTP, không log headers/key. Endpoint `/native/stable/manifest.json`, `/native/testing/manifest.json`, `/assets/{tag}/{app.bin}`; không sửa manifest đã ký. Token GitHub không theo redirect tới CDN.

Biến server: TEO_PUBLIC_HTTPS_BASE, TEO_DEVICE_KEYS, GITHUB_APP_ID, GITHUB_INSTALLATION_ID, GITHUB_APP_PRIVATE_KEY_FILE. Xem distribution/README.md. Chưa triển khai/kiểm thử end-to-end, không coi mã relay là dịch vụ đang chạy.

Khi đã có server, provision riêng qua USB Serial (không nhập khóa vào hội thoại AI):

`TEO_OTA_CONFIG {"relay_url":"https://OTA-DOMAIN","relay_key":"DEVICE-READ-KEY"}`

Khóa dài16–128ký tự, chỉ lưu NVS `teo_ota_v111`, không in lại. Không đưa GitHub PAT vào lệnh này. Khóa thiết bị vẫn là bí mật đọc firmware; cần có cơ chế thu hồi phía server và bảo vệ thiết bị.

MCP: self.ota.check/status/install/auto_install/channel. “Kiểm tra bản cập nhật”, “Robot đang chạy phiên bản nào?”, “Cập nhật phần mềm”, “Bật/tắt cập nhật tự động”. Tự cài mặc định tắt; kiểm tra vẫn chạy. Để cài cần nói “xác nhận nguồn ổn định” khi robot đang nghe (hiệu lực2phút), sau đó yêu cầu cập nhật. Đây là xác nhận của người dùng, KHÔNG đo pin/điện áp. Robot không có cảm biến nguồn. Không cài khi motor đang chạy hoặc đang có lời nói/âm thanh; khóa motor trong bảo trì, không tự chạy lại.

OTA chỉ ghi slot app không hoạt động. Kiểm RSA2048-SHA256, canonical toàn bộ trường quyết định, SemVer đúng, kênh, board/GPIO/partition, kích thước, SHA256 và descriptor trước chọn boot. HTTPS xác minh CA, không theo redirect ở thiết bị. Tải hỏng thì abort slot mới, app cũ vẫn giữ. Kiểm bootloader thật trong flash bằng SHA256 đã ghim, không chỉ dựa vào config compile app. Sau USB migration, bootloader hỗ trợ rollback; app pending chỉ được đánh dấu valid sau kiểm tra khởi động60giây. Chưa thử cắt điện/rollback trên robot.

Các bản tương lai phải giữ cùng bootloader đã ghim tại v1.1.1: dùng rollback_bootloader.lock.json và asset bootloader.bin của Release này; không ghim tùy tiện digest mới theo ngày build, không đổi partition. Nếu cần thay bootloader phải có đợt USB migration mới, không tự flash qua OTA app.
