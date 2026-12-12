# STM32 Ultrasonic and Environmental Sensor Monitor

Bare-metal Embedded C firmware for NUCLEO-L432KC (Cortex-M4) using CMSIS registers.

## Features

- HC-SR04 distance polling with timeout handling.
- SSD1306 128 × 64 OLED with a 1,024-byte framebuffer and 5 × 7 font.
- BMP280 temperature and pressure compensation using factory calibration.
- I2C timeout, NACK and bus recovery handling.
- USART1 telemetry configured at 9600 baud.

## Project media

![Project photo 1](image%201.jpeg)

![Project photo 2](image%202.jpeg)

[View the original project video](video.mp4)

The media are existing project records. Distance accuracy, refresh rate and power consumption are not independently measured.

## Source and setup

The [firmware source](%23include%20stm32l4xx.h.txt) is stored as text. Copy it into a new STM32L432KC CMSIS project as main.c with matching startup code, linker script and CMSIS headers. The source configures HSI16 and initializes peripherals at register level.

| Peripheral | Pins in source |
|---|---|
| HC-SR04 | PA0 trigger, PA1 echo |
| I2C1 | PB6 SCL, PB7 SDA |
| USART1 | PA9 TX, PA10 RX |

Use suitable voltage levels for every signal, including level reduction on a 5 V ultrasonic echo. This source implements distance monitoring rather than gesture classification.

## Author

Mohamed Shadab Raza S
