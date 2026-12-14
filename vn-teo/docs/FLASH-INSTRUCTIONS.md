# Nạp TÈO v1.2.3 qua USB

Chỉ nạp APP BIN vào phân vùng đang khởi động theo log mới nhất. `ota_0` dùng `0x20000`. `ota_1` dùng `0x620000`. Tắt Erase All. Chọn đúng một địa chỉ. Các phần bootloader, bảng phân vùng, otadata, NVS, robot_data và assets riêng không có trong gói nạp.

Với esptool dùng `esptool --chip esp32s3 --port COMx write-flash 0x20000 teo-xiaozhi-vn-1.2.3-app.bin` nếu log boot ghi ota_0. Nếu log boot ghi ota_1, thay địa chỉ bằng `0x620000`. Thay COMx bằng cổng thực tế. Khi quay lại, nạp APP v1.2.2 vào đúng slot đó.
