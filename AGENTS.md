# Nhiệm vụ hiện hành: TÈO v2.0.2 WIFI CONTROL & MOTOR
Base chính xác v2.0.1-testing 7862a440b55951b8343af947de3edf6d0620bcf3; branch feature/teo-v2.0.2. Giữ GPIO, Tiểu Trí, nguồn, audio, NVS/partition/bootloader và release cũ. Thêm HTTP LAN tùy chọn, mặc định tắt; một task chỉ khi bật, PIN ghép nối, lease 500ms, STOP ưu tiên. 13 mức PWM 40–100; tự hành mặc định 60, cap75; lùi có điều kiện tối đa 2s chỉ theo đoạn vừa tiến ước lượng, không lặp, không bỏ khóa ECHO/10cm. Giảm redraw trong servo settle, không khẳng định chữa nhiễu điện. Kiểm thử host trước một lượt GitHub-hosted Ubuntu; APP-only Testing; không Stable hoặc nạp robot.

---

# Nhiệm vụ hiện hành: TÈO v2.0.1 SMART AUTONOMOUS & VOICE FIX
Phạm vi này ưu tiên hơn nhiệm vụ v1.2.5 lịch sử bên dưới. Parent ba152849210f4f9ceb2f27648598a5092584fc5b; branch feature/teo-v2.0.1. Giữ nguyên GPIO, nguồn Tiểu Trí, partition/bootloader/NVS, không xóa nhánh/release cũ. Chỉ sửa notice Detect/maintenance, AFE lifecycle hẹp, tự hành fail-safe và voice/PWM liên quan. Không task mới, không thêm media/OTA/camera/SLAM, không chạy self-hosted. Host safety checks trước một lượt build ESP-IDF5.5.1 GitHub-hosted Ubuntu. Theo dõi workflow tới kết thúc, chỉ xuất APP-only v2.0.1-testing khi đạt, không Stable hoặc nạp robot. Không tự lùi mù; STOP/emergency/fault hủy quyền, ECHO/vật cản giữ nhiệm vụ nhưng dừng và đo lại. Báo cáo trung thực hardware chưa kiểm.

---

# v1.2.5 Display & Smart Sensor scope
- Exact baseline: feature/v1.2.2-motor-fix at7a21098b24fc232345e31b0ee3a13bc73887dfc7, released1.2.2-motorfix.1-testing. Do not inherit1.2.3/1.2.4. Branch feature/xiaozhi-vn-v1.2.5.
- At most TWO full hosted Ubuntu builds for this task. Group host/module checks first; no ASUS, no artifact storage, no paid services.
- Testing/USB APP only; no new OTA, no bootloader/table/NVS writes, no old release/tag removal. Never promote Stable before owner hardware confirmation.
- Fixed160x128 ST7735 hardware landscape, no software rotation/GIF/FFT/media. Retain speech MIC/AFE/Opus/TTS/DAC,volume,system sounds and exact shared dependency versions.
- Existing hardware task owns HC-SR04 default ON, servo21 center90, guard default ON. Raw valid<=10cm stops all speeds40/75/100; missing/stale/invalid ECHO fails closed; valid clear1s releases only obstacle gate. Never clear emergency/fault/button locks automatically, never replay motion.
- Greet once/boot over existing protocol when online, using actual measured distance. Transport accepted != TTS/acoustic proof. No heavy offline TTS. Distinguish all host/link/static memory results from device geometry,servo direction,braking,voice/acoustics and runtime heap measurements.

# v1.1.6 stability/audio/media/one-touch OTA scope
- Inherit releasedv1.1.5 a9d1663; branch feature/xiaozhi-vn-v1.1.6. At most TWO full GitHub-hosted Ubuntu builds; no ASUS. Complete targeted host/module checks first.
- Reuse pinned native Helix/ESP AAC; no SD/new music services/AEC/offline wake/camera. Preserve all GPIO,6MB table,bootloader,RSA,NVS and old releases.
- One voice request stops motor/media then installs only newer compatible signedStable with power attestation and safe resources. Never claim voltage measured. Distinguish host/network source probes from ESP hardware/audio/rollback tests. Do not publish autoStable with known critical defects.

# v1.1.5 stability/display/motor scope
- User authorizes new v1.1.5 task, inherit released v1.1.4 47cd6af. Branch feature/xiaozhi-vn-v1.1.5. Maximum TWO full hosted Ubuntu builds for this task; group changes and host tests first. No ASUS runner.
- Fix existing media memory/lifecycle and conversation stability; no new music sources, SD, AEC, wakeword, camera or other feature expansion.
- Preserve every GPIO, RSA key, embedded assets hash,6MB table, bootloader and NVS. New Stable must be accepted by the unmodified v1.1.4 OTA policy. Do not request USB if compatible; physical OTA still requires safe power and idle motors.
- Lightweight animated face + single bottom marquee; mouth driven by real PCM metrics. Preserve sensor25cm guard, servo21, range39/40 and offline button38.
- Keep actual hardware tests distinct from software/CI. Preserve old releases.

# v1.1.4 full-function scope (supersedes conflicting historical scopes)
- Inherit v1.1.3 0b74922, branch feature/xiaozhi-vn-v1.1.4-full-function. At most TWO full Ubuntu-hosted builds; run host tests and preparation first. No ASUS runner.
- User requires actual6MB slots0x20000/0x620000; robot_data0xC20000 unchanged. Embed pinned assets inside APP. Never write assets0xA20000, bootloader, table, NVS or otadata during upgrade.
- Preserve RSA signing Secret/public key, TLS, rollback, all old releases and existing motor4/5/6/7, MIC17/15/16, DAC13/18/8, TFT12/11/10/9/14. User authorizes button38, servo21, TRIG39/ECHO40 divider. Sensors default opt-in; no automatic drive.
- Report AEC/offline Vietnamese wakeword limitations honestly; physical button must provide offline stop/listen fallback. Do not claim hardware motion/acoustics/rollback from CI.

# Emergency v1.1.3 scope (supersedes conflicting older version notes)
- Inherit exact v1.1.2 afb7f03; branch feature/xiaozhi-vn-v1.1.3-ota-bootloop. Fix HTTP TX redirect bounds/error cleanup/boot delay/low-memory recovery only; no new hardware features.
- User confirms actual board has 6MB slots at0x20000/0x620000, robot_data0xC20000. Do not flash partition/assets/otadata or bootloader. Distinguish native build reference4MB layout from physical6MB. Missing assets alone must not fail boot health; incompatible signedOTA remains blocked.
- Preserve v1.1.2 MIC/DAC jitter fixes, two motors, GPIO, TFT, NVS/account/RSA. Keep HTTPS and watchdogs. Never reboot/abort due only to check failure; successful installation or genuine pending-verify health failure are separate.
- Ubuntu hosted, group changes before build. Mandatory fault-injected actual HTTP implementation tests. Preserve old releases; publish APP-only recovery and exact new ELF/MAP. Old v1.1.2 ELF was not retained; do not claim exact backtrace decoding without matching SHA.

# Current task v1.1.2 Public OTA (supersedes conflicting historical scopes below)
- Owner explicitly authorizes making only TEO-ROBOT Public after auditing complete Git history and Release assets. Branch feature/xiaozhi-vn-v1.1.2-public-ota inherits native v1.1.1 f26c53f. Do not delete old releases.
- GitHub-hosted Ubuntu/IDF5.5.1, no ASUS. Keep current native AI/MIC/DAC/TFT/two voice motors and all GPIO. Do not activate absent servo/HC-SR04.
- Public Stable-only signed app OTA, no PAT/relay on ESP; boot and30min, genuine voice request may install when safe. Preserve RSA public key and existing signing Secret. Confirm actual boot/partition/assets hash; preserve v1.1.1 rollback bootloader exactly. NVS/data unchanged. No early mark-valid before health check.
- Stop/inhibit motor on OTA. Defer moving/audio active/unassured power. No voltage sensor: explicitly distinguish user UPS attestation from measured supply. No hardware success claims from host tests/build.
- Audio jitter360ms/maxwait500ms is a software policy; measure starvation/queue counters and listen on robot to validate improvement. Keep certificate verification/watchdogs.
- No Actions artifacts or new paid services; sanitized reports via job outputs and Release assets only. Factory merged BIN is never a configuration-preserving upgrade.

# Current task: native Xiaozhi VN for existing TEO pins
- User supplied IOT-AI-VN/xiaozhi-esp32_vietnam and authorized customize/build BIN for current wiring; branch feature/xiaozhi-vn-teo-pins. Pin upstream 137deb6791a93e4571dc6e183d1c0960ed8b22af; patch profile in vn-teo/. Do not replace existing TEO application sources.
- Build only GitHub-hosted Ubuntu one board with fixed IDF; preserve old releases and private repository. No ASUS, no artifacts, no embedded credentials.
- Native voice build is separate from TEO Dashboard/motor/map/calendar/AutoOTA. Explain limits; do not claim native firmware preserves those services. Motor GPIO4/5/6/7 remain LOW, no movement tools.
- Existing TFT12/11/10/9/14, MIC17/15/16, PCM13/18/8 fixed. Disable sample lamp18, SD, touch and unused sensors. Preserve native streaming, use Vietnamese LVGL font.
- Native assets require USB migration partition: both app slots4MB with original starts0x20000/0x620000, assets2MB0xA20000. Retain nvs0x9000+0x6000 and robot_data0xC20000+0x3E0000 exactly. Package checks actual flasher_args and binary table. Never erase NVS, never offer merged overwrite as data-preserving. Old signed TEO OTA not compatible with migration.
- Keep TLS/watchdog, prevent generic server firmware auto-install overriding custom GPIO; provisioning remains native at current account server. Data stays on flash but namespaces differ, native Wi-Fi/pairing may need setup. Build != hardware test; do not claim fastest latency without real measurement.

# TEST.6 AI stack fragmentation
- Actual TEST.5 UI: task needs32768, largest31744 despite free140775. Reserve32KB internal stack before Wi-Fi; persistent static task with notifications, never delete/reallocate per utterance. Keep size/watchdog/TLS/GPIO/NVS.
- Branch feature/v0.4.0-test.6-ai-stack; Ubuntu; preserve all releases. No claim WSS physical success from CI.

# TEST.5 recovery and voice
- Kế thừa TEST.4, feature/v0.4.0-test.5; Ubuntu hosted. So sánh release binaries/headers, không suy đoán nguyên nhân ROM chỉ từ MD5 hoặc tăng watchdog.
- Không xóa NVS; sparse recovery chỉ app/otadata, bootloader tùy chọn nếu cần thực sự; kiểm tra partition/RSA/DIO/16MB/PSRAM.
- Tự nghe lúc boot chỉ sau opt-in lưu NVS; tắt MIC phải dừng RX/AI. Không tắt watchdog/TLS.

# TEST.4 memory fix
- Kế thừa TEST.3. TLS allocation failure0x7f00 trên robot; fix PSRAM TLS/speaker queue + truthful AI error states.
- Branch feature/v0.4.0-test.4-memory-fix; Ubuntu hosted; giữ toàn bộ dữ liệu/pin/partition/RSA. Không nạp lại thiết bị/account.

# Phạm vi TEST.3
- User yêu cầu kế thừa TEST.2, nhánh feature/v0.4.0-test.3. Ubuntu hosted; sửa/build tới thành công.
- Cho phép bật PCM5102A I2S1 TX13/18/8, không thay MIC RX0 17/15/16. GPIO khác giữ nguyên.
- AI voice/TFT Unicode/mạng; giữ TLS, NVS, khóa ký/phân vùng. Wakeword chưa có model thì báo rõ.

# Phạm vi v0.4.0-test.2 — yêu cầu bắt buộc mới
- Branch feature/v0.4.0-test.2-fix; kế thừa test.1, chỉ Ubuntu GitHub-hosted. Chủ động sửa/build đến thành công; gộp trước build, không đọc/in log toàn bộ.
- Không đổi GPIO hiện tại hoặc khởi tạo phụ kiện chưa lắp. Ưu tiên TFT non-DMA transfer limit, mic real capture/WAV, Wi-Fi, safe motor, signed AutoOTA.
- AutoOTA kiểm tra sau boot và 30 phút, default install OFF, Stable/Testing, full authorization manifest signed incl URL/deploy/compat. Preserve old RSA/NVS/partition; application slot only, no bootloader/partition writes. No PAT in firmware.
- Chưa có đo nguồn: chỉ cài khi dừng/khóa và người dùng xác nhận nguồn/UPS. Hiển thị đúng là xác nhận, không phải measurement.
- Source repo Private: không tự công khai mã/BIN hoặc đổi visibility; cần chủ repo cho phép mirror hoặc relay có credentials server. Không giả báo đã vận hành nếu private distribution chưa được cấp quyền.
- Giữ Android/Xiaozhi account; provisioning chỉ theo nút, TLS valid, không tự tải/nạp firmware upstream. Loa/wakeword chưa có model/phần cứng thì báo chưa triển khai.
- Build tests khác hardware tests; bản test.2 có imageversion0.4.0.2 để test.1 manualOTA nhận, release SemVer0.4.0-test.2 dùng AutoOTA. Không ghi đè release cũ.

# Phạm vi v0.4.0-test.1 — yêu cầu người dùng 03/12/2026
- Ubuntu GitHub-hosted; nhánh feature/v0.4.0-hardware-test, không ASUS/self-hosted. Yêu cầu mới cho phép sửa đến build thành công; gộp trước build, không tự tăng số lượt vô ích.
- Sơ đồ vật lý mới thay sơ đồ v3: LEFT GPIO4/5, RIGHT GPIO6/7 (hai motor/bên chung tín hiệu); TFT SCK12 MOSI11 DC10 RESET9 CS14; mic WS15 SD16 BCLK17 LEFT. Không đổi chân này. Không kích hoạt loa/PCM5102, servo, HC-SR04, Funduino.
- PWM thủ công 0–100%, boot disarmed, STOP/loss/lease/ramp/dead time còn hiệu lực. Không tự hành hoặc tự arm bởi AI. Cấu hình motor v4 tách khỏi v3, đèn GPIO4/5 cũ bị khóa.
- Giữ NVS/OTA partition layout và khóa ký. Release tag v0.4.0-test.1, app/manifest numeric0.4.0 để old OTA validator nhận. Không erase NVS tự động. Không giả lập microphone/ASR hoặc tuyên bố kiểm thử phần cứng từ CI.
- Giữ app Tiểu Trí cũ; phép thử I2S->Opus->WSS chỉ thủ công, nhận STT/text thật, loa tắt. NVS account cũ không bị ghi đè.

# Phạm vi v0.3.1 — yêu cầu đầy đủ của người dùng
- GitHub-hosted Ubuntu, workflow_dispatch; không ASUS/self-hosted, không yêu cầu cài phần mềm trên laptop. Gộp firmware và Android trước build; tối đa hai lượt pipeline.
- Giữ GPIO1/2 sau, GPIO10/42 trước, phân vùng/NVS, khóa OTA và khóa ký APK. Motor đã được người dùng xác nhận chạy qua app. Không tự arm; mặc định voice200ms, rear≤3s, front voice≤200ms. Giữ STOP/ramp/dead time/heartbeat và khóa đèn chưa xác nhận.
- Tích hợp MCP trong Android bằng mic/loa điện thoại. Tool trả kết quả API thật; có consent gate và chống lặp. Không thêm GPIO/phần cứng tương lai.
- OTA phải nhận được từ 0.3.0-diag1 bằng manifest số phiên bản0.3.1 và khóa ký cũ, không Erase Flash. Không công bố Release trước khi firmware, APK, kiểm thử và certificate đều qua. Phân biệt rõ CI và thử phần cứng/máy chủ thực.

# Phạm vi hiện tại: TÈO v0.3.0 — yêu cầu người dùng 28/11/2026
- Yêu cầu mới nhất 28/11/2026: sửa và build firmware trên GitHub Ubuntu để người dùng tải binary và tự nạp bằng tool. Cho phép workflow_dispatch Ubuntu một board, tối đa hai lần build; không yêu cầu Python/helper ASUS cho luồng này. Không đổi EMR/Voice Trigger hoặc runner của chúng.
- Chỉ cơ cấu rear-drive/front-rotate: GPIO1/2 motor sau, GPIO10/42 motor trước. Không dùng differential drive cho xe thật.
- GPIO/LEDC thật chỉ ở vehicle_service.cpp, không chạy trước xác nhận. Mỗi reset/config/mất Wi-Fi/OTA đều khóa, không tự khôi phục chuyển động.
- Mặc định 30%, cap50%, front200ms (50–500ms), dead time đảo chiều150ms, heartbeat450ms, lệnh chạy tối đa3s. STOP latch ưu tiên.
- LED mặc định pin -1 và khóa; GPIO4/5 chỉ đề xuất, phải kiểm tra xung đột và xác nhận điện áp/cực/hạn dòng.
- AI không được arm/reset/config GPIO. MCP endpoint LAN không đồng nghĩa đã tích hợp vào Xiaozhi; client hiện tại tách ở Android, không sửa pairing tùy tiện.
- Không flash thay một image Xiaozhi khác nguồn trước khi backup/nhận diện. Không erase toàn Flash/NVS. Không phát hành v0.3.0 final trước kiểm thử phần cứng.
- Helper ASUS chỉ loopback có token+Origin, hành động cố định. Không thêm shell tùy ý; không log/upload dump chứa thông tin riêng.

## Quy định nền tảng từ giai đoạn v0.1.0 (áp dụng khi không mâu thuẫn phạm vi trên)

# ROBOT TEO
- Ưu tiên tiết kiệm token; chỉ đọc mã liên quan, không rà soát toàn bộ nhiều lần.
- Sửa từng phần, không viết lại file nếu không cần. Gộp thay đổi trước build.
- Dùng thư viện hiện có. Giữ upstream MIT và commit đã ghim. Không tự chạy workflow upstream.
- Chỉ ESP32-S3 N16R8; không tùy tiện gán GPIO, đặc biệt chân Flash/PSRAM/USB/boot.
- v0.1.0 headless: không khởi tạo motor/mic/loa/LCD/LiDAR/IMU khi chưa có sơ đồ và driver.
- Motor chỉ mô phỏng; lệnh dừng ưu tiên. Mất lệnh phải tự dừng. Phần cứng an toàn chưa xác minh thì không chạy thật.
- Ưu tiên robot độc lập; Internet chỉ dành AI hội thoại và đồng bộ thời gian.
- Giữ tương thích schema NVS, bản đồ và OTA; không xóa NVS tự động.
- Giữ khóa công khai OTA. Khóa riêng chỉ Actions Secrets, không commit/in log/firmware.
- Chỉ workflow_dispatch Ubuntu, một board, timeout 20 phút, không tự build mỗi commit.
- Không Artifacts. Không cache Actions khi storage gần đầy; ưu tiên image ESP-IDF cố định, không tải lại toolchain từ đầu.
- Không tự nâng gói/phát sinh phí. Kiểm tra ngân sách; tối đa hai lần build trong nhiệm vụ, sau đó báo lỗi.
- Không chạm EMR/Voice Trigger/ASUS-EMR. ASUS chỉ tài liệu ở giai đoạn này.
- Phân biệt kiểm thử host, build firmware và kiểm thử phần cứng. Không tuyên bố ổn định phần cứng khi chưa thử.

