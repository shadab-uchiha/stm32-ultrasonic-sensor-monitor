# STM32CubeL4 distribution or separate CMSIS core and device checkouts.
CORE ?= $(CUBE)/Drivers/CMSIS
DEVICE ?= $(CUBE)/Drivers/CMSIS/Device/ST/STM32L4xx
TEMPLATES = $(DEVICE)/Source/Templates
STARTUP = $(TEMPLATES)/gcc/startup_stm32l432xx.s $(TEMPLATES)/system_stm32l4xx.c
ARCH = -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
FLAGS = $(ARCH) -DSTM32L432xx -Os -ffunction-sections -fdata-sections -I$(CORE)/Include -I$(DEVICE)/Include
LINK = --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections

.PHONY: all sensor
all: sensor

build:
	mkdir build

sensor: | build
	arm-none-eabi-gcc $(FLAGS) $(LINK) -TSTM32L432KC.ld -Wl,-Map=build/sensor.map $(STARTUP) $(filter-out test_%.c,$(wildcard *.c)) $(LIBS) -o build/sensor.elf
	arm-none-eabi-objcopy -O binary build/sensor.elf build/sensor.bin
	arm-none-eabi-size build/sensor.elf
