# GPIO cố định v1.2.5

| Thiết bị | GPIO |
|---|---|
| Motor trái L298N IN1/IN2 |4/5|
| Motor phải L298N IN3/IN4 |6/7|
| INMP441 BCLK/WS/SD |17/15/16|
| PCM5102A BCK/LCK/DIN |13/18/8|
| TFT SCK/MOSI/DC/RESET/CS |12/11/10/9/14|
| SG90 |21|
| HC-SR04 TRIG/ECHO |39/40|
| Nút pull-up,nhấn xuốngGND |38|

Flash16MB/PSRAM8MB; bảng phân vùng6MB giữ nguyên. ECHO phải qua chia áp. Nguồn motor riêng,GND chung. DAC SCK=GND,XSMT kéo3V3qua2.2kΩ. HC mặc định bật,servoPWM giữa90,không tự chạy bánh. TFT160×128swapXY=true,mirrorX=true,mirrorY=false,offset0/0; không xoay động.
