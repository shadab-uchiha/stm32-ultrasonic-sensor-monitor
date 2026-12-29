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

- HSI16 and TIM2: 1 MHz, 32-bit free-running timer for timer-based pulse-width measurement using GPIO polling and short trigger delays.
- Distance: echo pulse duration × 343 m/s ÷ 2 (nominal room-temperature sound speed). Reject timeout and values outside 20–4000 mm.
- BMP280: calibration read, temperature and pressure compensation; failed reads are reported as NA.
- SSD1306: 1024-byte framebuffer; I2C timeouts, error flags and open-drain bus recovery.
- An absent OLED or BMP280 does not stop distance telemetry. The firmware retries the missing device periodically.

## Build

With Arm GCC/newlib, GNU Make and STM32CubeL4 V1.18.2 installed, run the following from the repository root. The Cube path should contain no spaces.

```sh
make CUBE=/path/to/STM32Cube_FW_L4_V1.18.2
python verify_images.py
python host_tests.py
```

The linker places the vector table at 0x08000000. Build outputs include an ELF, BIN and linker map. Host tests use GCC, gcov and Python 3.11.

```mermaid
flowchart LR
    Trigger --> Rise[Poll PA1 for rise] --> Fall[Poll PA1 for fall]
    Fall --> Report[Distance or timeout]
    Report --> Sensors[Read BMP280 and refresh available display]
    Sensors --> UART
```

The main loop polls the echo without servicing I2C or UART in the capture interval. A timeout ends the sample. The manager continues distance telemetry when a device is absent and retries initialization every two seconds. Separate modules own the timer and UART, I2C transactions, ultrasonic timing, BMP280 compensation and display framebuffer. Tests check the Bosch reference vector, wraparound, missing edges, disconnected device responses and clipped glyphs. Electrical recovery and the minimum measurable pulse still need board validation.

[Bosch compensation example, section 3.12](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmp280-ds001.pdf)

## Bench evidence

![Original project photo 1](media/image-1.jpeg)
![Original project photo 2](media/image-2.jpeg)

[Original project video](media/video.mp4)

The photos and video document the earlier prototype. The revised timer-based source has not been verified on the physical board (hardware has been dismantled). Known-distance checks (10, 50 and 100 cm), reference temperature/pressure comparison, and I2C unplug recovery have not been run.

Mohamed Shadab Raza S
