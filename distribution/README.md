# Phân phối an toàn khi TEO-ROBOT Private

ESP32 không thể đọc Releases Private bằng HTTPS ẩn danh. Không nhúng PAT GitHub; không đổi repo nguồn sang Public và không công khai BIN khi chưa được chủ repo cho phép.

Hai lựa chọn:
1. Repo phân phối Public riêng chỉ chứa BIN và manifest đã ký: cần chủ repo cho phép công khai BIN và cần GitHub App/credential CI có quyền xuất bản vào repo đích. Firmware không giữ credential này. Nguồn gốc `repository` trong chữ ký vẫn là TEO-ROBOT. CI phải ký URL BIN của repo phân phối, không sửa manifest sau ký.
2. Relay HTTPS riêng: `relay.py` chỉ đọc Releases đã phát hành và các asset manifest/OTA BIN. GitHub App được cài chỉ vào TEO-ROBOT với Contents:read; private key/installation token ở server. ESP nhận khóa đọc OTA riêng có thể thu hồi; khóa này không có quyền GitHub và không trả về từ Dashboard/diagnostic. Endpoint API và firmware đều được xác thực HTTPS ở ESP, đồng thời firmware kiểm chữ ký RSA của chủ repo và SHA256.

Relay không được triển khai tự động trong repo: cần domain/server và GitHub App được chủ tài khoản cấp quyền. Biến môi trường server: `TEO_PUBLIC_HTTPS_BASE`, `TEO_DEVICE_KEYS` (danh sách capability riêng cho thiết bị), `GITHUB_APP_ID`, `GITHUB_INSTALLATION_ID`, `GITHUB_APP_PRIVATE_KEY_FILE`. Chạy với Python3.12 + OpenSSL dưới tài khoản dịch vụ, file private key chỉ account đó đọc. Giữ port8088 loopback; reverse proxy HTTPS/CA hợp lệ, không tắt TLS. Không dùng log access chứa headers/URL có secrets. Có thể triển khai cùng hệ thống người dùng đã quản lý; không tự phát sinh phí hosting.

Trên Dashboard chọn relayURL và nhập capability vào ô khóa relay, lưu vào NVS. Dữ liệu báo cáo không xuất capability. Relay giữ manifest nguyên bản (không sửa URL đã ký); ESP chuyển đường tải GitHub source sang `/assets/{tag}/{filename}` cùng relay, hash/chữ ký vẫn ràng buộc nội dung gốc. Không có API tải source hoặc duyệt tệp tùy ý.

Nếu chưa có một trong hai lựa chọn, firmware vẫn kiểm tra theo lịch nhưng báo nguồn Private/chưa cấp quyền và KHÔNG tự cài. OTA thủ công có chữ ký vẫn hoạt động. Không thể tuyên bố Auto OTA từ repo Private đã vận hành nếu relay/mirror chưa được cấp quyền và kiểm chứng.
