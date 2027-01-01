CORE = Drivers/CMSIS
DEVICE = $(CORE)/Device/ST/STM32L4xx
STARTUP = Core/Startup/startup_stm32l432xx.s
HAL = Drivers/STM32L4xx_HAL_Driver
RTOS = Middlewares/Third_Party/FreeRTOS/Source
PORT = $(RTOS)/portable/GCC/ARM_CM4F
SOURCES = $(wildcard Core/Src/*.c $(HAL)/Src/*.c $(RTOS)/*.c) $(PORT)/port.c $(RTOS)/portable/MemMang/heap_4.c $(RTOS)/CMSIS_RTOS_V2/cmsis_os2.c
ARCH = -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
FLAGS = $(ARCH) -DSTM32L432xx -DUSE_HAL_DRIVER -I$(HAL)/Inc -I$(HAL)/Inc/Legacy -Os -ICore/Inc -I$(PORT) -I$(RTOS)/include -I$(RTOS)/CMSIS_RTOS_V2 -ffunction-sections -fdata-sections -I$(CORE)/Include -I$(DEVICE)/Include
LINK = --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections

.PHONY: all sensor
all: sensor

build:
	mkdir build

sensor: | build
	arm-none-eabi-gcc $(FLAGS) $(LINK) -TSTM32L432KCUX_FLASH.ld -Wl,-Map=build/sensor.map $(STARTUP) $(SOURCES) $(LIBS) -o build/sensor.elf
	arm-none-eabi-objcopy -O binary build/sensor.elf build/sensor.bin
	arm-none-eabi-objcopy -O ihex build/sensor.elf build/sensor.hex
	arm-none-eabi-size build/sensor.elf
