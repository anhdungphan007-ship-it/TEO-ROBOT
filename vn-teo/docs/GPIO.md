# GPIO TÈO v1.1.4 — ESP32-S3 N16R8

| Bộ phận | Tín hiệu / GPIO |
|---|---|
| Hai motor L298N | trái IN1=4 IN2=5; phải IN3=6 IN4=7 |
| INMP441 | BCLK17 WS15 SD16; L/R=GND; VDD3V3 |
| PCM5102A | BCK13 LCK18 DIN8 SCK=GND; XSMT kéo3V3 qua2.2kΩ |
| TFT128×160 | SCK12 MOSI11 DC10 RESET9 CS14; VCC/LED3V3 |
| SG90 | signal21; nguồn5V riêng đủ dòng, GND chung |
| HC-SR04 | TRIG39 ECHO40 **qua chia áp5V→3V3**, nguồn5V |
| Nút nhấn nhả | GPIO38—nút—GND; pull-up nội, không cấp5V |

19 chân tín hiệu không trùng. LEDC motor timer0/channel0–3; servo timer1/channel4. Không dùng GPIO21 cho USB/JTAG ở cấu hình này. Cảm biến mặc định tắt; servo không phát xung lúc boot. Không có đo pin: OTA dùng xác nhận UPS của chủ thiết bị, không giả làm đo điện áp.
