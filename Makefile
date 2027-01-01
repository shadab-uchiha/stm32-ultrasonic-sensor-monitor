CORE = Drivers/CMSIS
DEVICE = $(CORE)/Device/ST/STM32L4xx
STARTUP = Core/Startup/startup_stm32l432xx.s
SOURCES = $(wildcard Core/Src/*.c Drivers/FreeRTOS/*.c Drivers/HAL/*.c)
ARCH = -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
FLAGS = $(ARCH) -DSTM32L432xx -DUSE_HAL_DRIVER -IDrivers/HAL -Os -ICore/Inc -IDrivers/FreeRTOS -ffunction-sections -fdata-sections -I$(CORE)/Include -I$(DEVICE)/Include
LINK = --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections

.PHONY: all sensor
all: sensor

build:
	mkdir build

sensor: | build
	arm-none-eabi-gcc $(FLAGS) $(LINK) -TSTM32L432KC.ld -Wl,-Map=build/sensor.map $(STARTUP) $(SOURCES) $(LIBS) -o build/sensor.elf
	arm-none-eabi-objcopy -O binary build/sensor.elf build/sensor.bin
	arm-none-eabi-objcopy -O ihex build/sensor.elf build/sensor.hex
	arm-none-eabi-size build/sensor.elf
