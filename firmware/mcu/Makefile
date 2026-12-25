CROSS ?= arm-none-eabi-
CC := $(CROSS)gcc
OBJCOPY := $(CROSS)objcopy
BUILD := build
FREERTOS := third_party/freertos

CFLAGS := -mcpu=cortex-m3 -mthumb -ffreestanding -fdata-sections -ffunction-sections \
	-Wall -Wextra -O2 -g -I. -I$(FREERTOS)/include -I$(FREERTOS)/portable/GCC/ARM_CM3
APP_CFLAGS := $(CFLAGS) -Werror
LDFLAGS := -mcpu=cortex-m3 -mthumb -nostartfiles -T mps2_an385.ld -Wl,--gc-sections -lm

APP_SRCS := startup.c board.c spi_imu.c frame.c main.c syscalls.c
RTOS_SRCS := $(FREERTOS)/tasks.c $(FREERTOS)/queue.c $(FREERTOS)/list.c \
	$(FREERTOS)/portable/GCC/ARM_CM3/port.c $(FREERTOS)/portable/MemMang/heap_4.c
SRCS := $(APP_SRCS) $(RTOS_SRCS)
OBJS := $(addprefix $(BUILD)/,$(notdir $(SRCS:.c=.o)))

vpath %.c . $(FREERTOS) $(FREERTOS)/portable/GCC/ARM_CM3 $(FREERTOS)/portable/MemMang

.PHONY: all clean
all: $(BUILD)/mcu_node.elf $(BUILD)/mcu_node.bin

$(BUILD)/%.o: %.c
	mkdir -p $(BUILD)
	$(CC) $(APP_CFLAGS) -c $< -o $@

$(addprefix $(BUILD)/,$(notdir $(RTOS_SRCS:.c=.o))): $(BUILD)/%.o: %.c
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/mcu_node.elf: $(OBJS)
	$(CC) $(OBJS) $(LDFLAGS) -o $@

$(BUILD)/mcu_node.bin: $(BUILD)/mcu_node.elf
	$(OBJCOPY) -O binary $< $@

clean:
	rm -rf $(BUILD)
