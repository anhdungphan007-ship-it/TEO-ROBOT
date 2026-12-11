# Serial at 115200 baud

With wheels lifted, send one command per line.

```text
TEO_MOTOR_TEST L 40 500 F 5000
TEO_MOTOR_TEST R 40 500 F 5000
TEO_MOTOR_TEST B 40 500 F 5000
TEO_MOTOR_TEST B 40 500 R 5000
TEO_MOTOR_STOP
TEO_MOTOR_STATUS
```

Use L/R/B, duty 1–40, frequency 500/1000/5000/15000 Hz, F/R and duration 1–10000 ms. Omitting duration uses 500 ms. A PWM readback is not wheel movement. GPIO38 remains the hardware stop. The measured 1.1.9 motor response supports 500 Hz as the default. Limits above 40% remain unavailable until user confirmation after current/voltage/temperature measurements.
