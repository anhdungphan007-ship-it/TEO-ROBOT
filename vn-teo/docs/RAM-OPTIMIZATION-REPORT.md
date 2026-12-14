# Kiểm tra RAM v1.2.4

Không đổi AFE, I2S, Opus, bộ đệm âm thanh, DMA và cấu hình phân vùng của v1.2.2. Một mảng chín mẫu có thể chép thành snapshot giá trị. TFT tạo widget một lần, dùng lại draw buffer cũ, cập nhật theo trạng thái từ 80 ms đến 1 s. Không có framebuffer thứ hai hoặc task hiệu ứng mới.

BUILD-REPORT so sánh APP BIN và SRAM tĩnh .dram0.data + .dram0.bss. Size-components, size-files và MAP cho biết các phân vùng/linker. Dùng TEO_MEMORY trên cùng robot để đo heap nội free/min/largest, PSRAM free/min và stack high-water cùng điều kiện. Đo trước/sau hội thoại, quét, HLS và phát/dừng lặp. Chưa có phép đo runtime hoặc chi phí đỉnh từng nhóm.
