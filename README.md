# STM32 ultrasonic sensor monitor

The NUCLEO-L432KC measures distance with an HC-SR04 and reads temperature and pressure from a BMP280. It displays the readings on an SSD1306 OLED and sends them over UART. The firmware uses STM32 HAL and FreeRTOS.

Open [Ultrasonic_CubeMX_FreeRTOS.ioc](Ultrasonic_CubeMX_FreeRTOS.ioc) for pin and clock settings. All sensor, display, UART and task code lives in [Core/Src/main.c](Core/Src/main.c). Keep edits inside the USER CODE sections so CubeMX preserves them.

## Circuit diagram

![NUCLEO-L432KC wiring for the HC-SR04, BMP280, SSD1306 and USB serial adapter](media/wiring.svg)

**Protect PA1.** Connect ECHO through 2.2 kΩ to PA1, then connect 3.3 kΩ from PA1 to ground. Never connect the 5 V ECHO output directly to PA1.

Both I2C modules share D5 (SCL) and D4 (SDA). Use 3.3 V pull-ups. For serial output, connect D1 to the adapter’s RX and share ground. Leave the adapter’s power pin disconnected.

## Run in STM32CubeIDE

1. Download and extract the repository. Choose **File → Import → General → Existing Projects into Workspace** and select the extracted folder.
2. Select **Ultrasonic_CubeMX_FreeRTOS** and press **Ctrl+B** to build.
3. Connect the board over ST-LINK USB. Select **Debug As → STM32 C/C++ Application**, then press **F8**.
4. Open the separate USB–UART adapter at **9600 baud, 8N1**.

## Hardware

**Hardware test passed** for the sensor setup shown below.

[Watch the demo](media/video.mp4)

![Sensor wiring](media/image-1.jpeg)
![Sensor monitor on the bench](media/image-2.jpeg)
