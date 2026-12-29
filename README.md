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

## Bench evidence

![Original project photo 1](media/image-1.jpeg)
![Original project photo 2](media/image-2.jpeg)

[Original project video](media/video.mp4)

The photos and video document the earlier prototype. The revised timer-based source has not been verified on the physical board (hardware has been dismantled). Known-distance checks (10, 50 and 100 cm), reference temperature/pressure comparison, and I2C unplug recovery have not been run.

Mohamed Shadab Raza S

