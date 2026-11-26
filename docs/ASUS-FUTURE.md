# Chuyển sang ASUS ở giai đoạn sau — chưa thực hiện

Thư mục riêng `F:\APK-Build\ESP32-Build`. Cài ESP-IDF v5.4.2 cùng toolchain/Python environment trong thư mục riêng; cache/build chỉ dành ESP32. Không đổi PATH hệ thống, Flutter/JDK/Android SDK/Gradle/Pub cache hoặc workflow EMR. Dùng shell export IDF theo phiên làm việc.

Giữ nguyên workflow Ubuntu. Khi được yêu cầu mới tạo workflow ASUS riêng, dùng label ESP32 riêng sau khi đăng ký runner phù hợp; không dùng hoặc sửa ASUS-EMR trong nhiệm vụ hiện tại. Checkout source, giữ đúng partitions và public OTA key, cấu hình secret ký tương ứng. Chạy host tests, build một board rồi so dung lượng. Không sao chép khóa riêng vào git, log hoặc bản firmware. Chưa cài gì lên laptop người dùng.
