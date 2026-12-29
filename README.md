# STM32 Ultrasonic and Environmental Sensor Monitor

Bare-metal Embedded C on NUCLEO-L432KC (Cortex-M4). Reads distance, temperature and pressure and displays them on an OLED and UART terminal.

## Hardware

| Peripheral | Pins |
|---|---|
| HC-SR04 trigger / echo | PA0 / PA1 |
| SSD1306 and BMP280 I2C1 | PB6 SCL / PB7 SDA |
| USART1 | PA9 TX / PA10 RX |

Use 3.3 V I2C pull-ups and suitable signal levels. Reduce the 5 V HC-SR04 echo to a safe 3.3 V signal with a voltage divider; share ground. Connect USART1 to a separate 3.3 V USB-to-UART adapter (not the board's default ST-LINK virtual COM port), 9600 baud, 8N1.

## Firmware

- HSI16 and TIM2: 1 MHz, 32-bit free-running timer for microsecond echo measurement and delays.
- Distance: echo pulse duration × 343 m/s ÷ 2 (nominal room-temperature sound speed). Reject timeout and values outside 20–4000 mm.
- BMP280: calibration read, temperature and pressure compensation; failed reads are reported as NA.
- SSD1306: 1024-byte framebuffer; I2C timeouts, error flags and open-drain bus recovery.
- An absent OLED or BMP280 does not stop distance telemetry. The firmware retries the missing device periodically.

## Build

Create a STM32CubeIDE project for STM32L432KC, include CMSIS startup/device files, and copy [main.c](main.c) into Core/Src and distance_math.h and bmp280_math.h into Core/Inc. Use the normal flash linker script and CMSIS device header. No HAL or RTOS is required by this application source.

Host-side calculation test: `gcc -std=c11 -Wall -Wextra -Werror test_sensor_math.c -o test_sensor_math && ./test_sensor_math`.

## Explain it in an interview

TIM2 counts microseconds while the ultrasonic echo is high. The distance is half the distance travelled by sound. I2C reads the BMP280 calibration and sensor registers and sends the OLED framebuffer. If either I2C device fails, the firmware reports the error and keeps measuring distance.

## Bench evidence

![Original project photo 1](image%201.jpeg)
![Original project photo 2](image%202.jpeg)

[Original project video](video.mp4)

The photos and video document the earlier prototype. The revised timer-based source is not yet verified on the physical board. Measure known distances (10, 50 and 100 cm), compare temperature/pressure against a reference, and unplug each I2C device to test recovery before claiming accuracy.

The source implements distance monitoring, not gesture recognition.

Mohamed Shadab Raza S

