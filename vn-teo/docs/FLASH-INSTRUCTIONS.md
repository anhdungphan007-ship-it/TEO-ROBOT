# Nạp TÈO v1.2.1 qua USB

Chỉ nạp APP BIN vào phân vùng đang khởi động theo log mới nhất. `ota_0` dùng `0x20000`. `ota_1` dùng `0x620000`. Tắt Erase All. Chọn đúng một địa chỉ. Các phần bootloader, bảng phân vùng, otadata, NVS, robot_data và assets riêng không có trong gói nạp.

Chọn Release có hậu tố `-lightweight`. Boot log vẫn ghi 1.2.1; dùng ELF SHA256 của release để phân biệt bản cũ.
