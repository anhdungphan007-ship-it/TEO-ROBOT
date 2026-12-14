# Kiểm thử Serial v1.2.3 Testing

Serial 115200, kết thúc bằng Enter. Nâng bánh khỏi sàn trước khi thử PWM.
- HELP, TEO_HELP
- TEO_MOTOR_STATUS, TEO_MOTOR_TEST L/R/B duty [500/1000/5000/15000 [F/R [ms]]], TEO_MOTOR_STOP
- TEO_NAV_START, TEO_NAV_STOP, TEO_NAV_STATUS, TEO_SCAN_STATUS
- TEO_SERVO_TEST deg, TEO_SERVO_CAL min max us_min us_max, TEO_SENSOR_TEST
- TEO_DISPLAY_STATUS, TEO_DISPLAY_TEST, TEO_DISPLAY_MODE auto/face/conversation/radar/motor/clock/music/system/warning/sleep
- TEO_MEMORY, TEO_RAM_STATUS, TEO_TASK_STATUS, TEO_SYSTEM_STATUS, TEO_AUDIO_STATUS, TEO_MEDIA_STATUS, TEO_MIC_TEST, TEO_DAC_TEST 440/1000

Serial motor độc lập giữ tối đa 40%, 10 giây. Cấp 2 và 3 chỉ đánh giá trên robot với giám sát, kiểm tra dòng/nhiệt/phanh. Thử GPIO38, STOP, mất mạng và rút ECHO. Sau dừng khẩn cấp nhấn/thả GPIO38 rồi mới ra lệnh mới. Kiểm tra chu kỳ quét đứng yên và sau đó thử nền trống, tốc độ cấp 1.
