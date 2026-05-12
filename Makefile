# STM32F407VG on STM32F4-Discovery: MAX7219 matrices + ITM trace
TARGET = blink

# Toolchain
CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size

# Source files
SRCS = \
	main.c \
	buzzer.c \
	buttons.c \
	max7219.c \
	tetris_game.c \
	tetris_music.c \
	spi_common.c \
	timebase.c \
	itm_trace.c \
	startup_stm32f407vgtx.c

# MCU flags
CPU   = -mcpu=cortex-m4
FPU   = -mfpu=fpv4-sp-d16
FLOAT = -mfloat-abi=hard
MCU   = $(CPU) -mthumb $(FPU) $(FLOAT)

# Compiler flags
CFLAGS  = $(MCU) -Wall -Wextra -Os -g
CFLAGS += -ffunction-sections -fdata-sections
CFLAGS += -std=c99

# Linker flags
LDFLAGS  = $(MCU) -TSTM32F407VGTx.ld
LDFLAGS += -Wl,--gc-sections
LDFLAGS += -nostdlib
LDFLAGS += --specs=nosys.specs

# Object files
OBJS = $(SRCS:.c=.o)

# Rules
all: $(TARGET).bin

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET).elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $@
	$(SIZE) $@

$(TARGET).bin: $(TARGET).elf
	$(OBJCOPY) -O binary $< $@

flash: $(TARGET).bin
	openocd -f interface/stlink.cfg -f target/stm32f4x.cfg \
		-c "program $(TARGET).elf verify reset exit"

clean:
	rm -f $(OBJS) $(TARGET).elf $(TARGET).bin

.PHONY: all flash clean
