# Kiểm thử motor v1.2.2-motorfix.1

Serial 115200. Kê bánh khỏi mặt đất cho lần thử đầu và thử từng lệnh.

| Lệnh | PWM kỳ vọng ở GPIO4/5/6/7 |
|---|---|
| `TEO_MOTOR_FORWARD` | PWM / 0 / PWM / 0 |
| `TEO_MOTOR_BACKWARD` | 0 / PWM / 0 / PWM |
| `TEO_MOTOR_LEFT 40 2000` | 0 / PWM / PWM / 0 |
| `TEO_MOTOR_RIGHT 40 2000` | PWM / 0 / 0 / PWM |
| `TEO_MOTOR_STOP` | 0 / 0 / 0 / 0 |

Các lệnh hướng mặc định 40%, 2000 ms. Có thể truyền cả hai tham số duty và mili giây. Thử 75% và 100% có giám sát, kiểm tra dòng, sụt áp và nhiệt driver. Ngắt bằng GPIO38 hoặc lệnh STOP. Kiểm tra `TEO_MOTOR_STATUS`, `TEO_SYSTEM_STATUS` và `HELP`. Lệnh `TEO_MOTOR_TEST L/R/B ...` giữ cú pháp và giới hạn cũ.
