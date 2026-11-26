# Kiến trúc và giới hạn v0.1.0

Các interface MotorController, EncoderManager, IMUManager, LidarManager, Localization, Navigation, MapManager, ObstacleAvoidance, CliffDetection và SafetyManager độc lập trong component robot. Không interface nào thao tác GPIO. Dừng xóa vận tốc và đích ngay. Lệnh mô phỏng chỉ cập nhật số và tự dừng 2 giây. Safety mặc định khóa, hardware_verified và localization_verified đều false; không có API mở khóa chạy thật.

Lệnh Việt hỗ trợ chuỗi văn bản: Đi tới, Đi lùi, Quay trái, Quay phải, Dừng lại, Đi đến phòng khách/bếp/Dona/Cà phê, Quay về vị trí xuất phát. Chưa có đường mic→nhận dạng→lệnh. Không coi text API là nhận diện giọng nói.

Bản đồ cố định khai báo A/B/C/E/F theo người dùng; không có kích thước, cửa hoặc tọa độ tự dựng. Dữ liệu nhập do người dùng hiệu chỉnh: width/height/resolution/calibrated/cells; metadata rooms/doors/pose lưu nguyên JSON, chưa dùng quyết định chuyển động. Thuật toán A* bốn hướng tránh cells=1/2, có kiểm tra biên và calibration. Chưa inflate tường theo kích thước robot nên đường A* chỉ phục vụ thử thuật toán, chưa đủ an toàn để chạy motor.

Định vị dùng LiDAR/encoder/IMU và scan matching trên bản đồ là giai đoạn sau: chưa có bộ lọc/sensor fusion, chưa đọc cảm biến, chưa quét bản đồ Ecovacs trực tiếp, chưa có SLAM. Muốn dùng ảnh Ecovacs cần số hóa, xác lập tỷ lệ theo ít nhất hai chiều đo thật và tọa độ cửa, hệ trục, footprint robot. Không giả định ảnh chụp là occupancy grid đã hiệu chỉnh.

ESP32-S3 240 MHz/8 MB PSRAM có khả năng thử bản đồ 256×256: occupancy ~64 KiB, g-cost+parent ~512 KiB, closed ~8 KiB, heap priority queue có thể thêm vài MiB tùy đường đi. Giới hạn thực phụ thuộc LiDAR, scan matching, tốc độ yêu cầu và audio/network chạy đồng thời. Chỉ có kiểm thử host, chưa đo latency/CPU/heap trên S3 nên chưa kết luận đủ cho navigation+AI đồng thời. Chưa cần đề xuất thêm máy tính cho đến khi đo phần cứng. Ưu tiên bản đồ cố định, downsample scan, giới hạn tốc độ/cửa sổ tìm kiếm, nhiệm vụ an toàn ưu tiên cao hơn AI.

Scheduler lưu cấu hình NVS; chạy theo hệ thống time offline sau NTP. Không duy trì thời gian qua mất nguồn khi thiếu RTC. Lịch đến phòng chỉ tạo yêu cầu navigation trong tương lai, phải qua localization và safety được kiểm thử. Nhắc hiện ghi log; loa chưa có driver.

Tích hợp Tiểu Trí sau: khôi phục codec/mic/wake-word tương thích upstream sau khi có pinout, tách task audio khỏi safety, chặn mọi lệnh chuyển động khi sensors stale hoặc mất định vị, stop luôn được ưu tiên. Internet chỉ cho hội thoại; control/localization/scheduler phải không phụ thuộc cloud.
