# Nạp TÈO Xiaozhi Việt Nam v1.1.2

Không dùng full BIN trên robot đang có cấu hình. Không chọn Erase all / Erase Flash.

## Robot đang dùng native v1.1.1

1. Ngắt nguồn motor, giữ nguồn ESP ổn định. Mở https://espressif.github.io/esptool-js/ trên Chrome laptop; Wi-Fi laptop vẫn dùng mạng nhà.
2. Stop Console nếu đang mở, Connect cổng COM của ESP32-S3. Nếu không bắt được: giữ BOOT, nhấn rồi thả RESET, thả BOOT.
3. Giữ flash mode/frequency/size = keep; **bỏ Erase all**.
4. Dùng file APP BIN trong cùng Release ở hai dòng:
   - `0x20000`: `teo-xiaozhi-vn-1.1.2-app.bin`
   - `0x620000`: cùng file APP BIN.
   Việc ghi cả hai slot dùng khi chưa biết slot đang chọn; giữ nguyên otadata và NVS. Hai bản fallback lúc này đều là v1.1.2; chỉ cập nhật OTA kế tiếp mới có bản cũ khác phiên bản để rollback.
5. Program; chờ hash verified; Disconnect, bấm RESET. Không cần ghi bootloader, partition hoặc ota_data khi nâng từ v1.1.1 đúng bootloader.
6. Kiểm tra phiên bản 1.1.2 và log `Rollback bootloader hash match=1`. Nếu không khớp, chưa dùng OTA; cần đối chiếu BUILD-REPORT/bootloader trước khi sửa bootloader.

Các offset trên được script package kiểm tra từ flasher_args.json và bảng phân vùng BIN của lần build. Xem ACTUAL-BUILD-OFFSETS.json và FLASH-OFFSETS.json kèm Release.

## Full BIN: chỉ thiết bị trống

`teo-xiaozhi-vn-1.1.2-FACTORY-ONLY-full.bin` tại `0x0` chứa cả bootloader, partition, otadata, app, assets. Padding sẽ ghi đè NVS/cấu hình hiện có. Không dùng cho mục tiêu bảo toàn cấu hình.

## OTA sau lần nạp này

Repo phải Public. Nói “kiểm tra bản cập nhật”; chỉ nhận Stable mới hơn, đúng chữ ký và phần cứng. Cần motor dừng, âm thanh đã yên, nguồn được bảo đảm. Không có cảm biến pin: chỉ khi UPS thật sự ổn định mới nói “UPS duy trì nguồn ổn định cho cập nhật” để lưu xác nhận một lần; hoặc “xác nhận nguồn ổn định” cho phiên 2 phút. Sau brownout, xác nhận UPS cũ không đủ: kiểm tra nguồn và xác nhận phiên mới.

Wi-Fi, Xiaozhi, bản đồ/lịch trong NVS và robot_data giữ nguyên khi nạp thưa/OTA. Không bảo đảm giữ cấu hình khi dùng full BIN.
