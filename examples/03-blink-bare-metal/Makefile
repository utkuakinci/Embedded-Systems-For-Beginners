# Build the bare-metal blink example with the Arm GNU toolchain.
#   make        build build/blink.elf, build/blink.bin and build/blink.hex
#   make flash  flash it with STM32CubeProgrammer
#   make clean  delete the build folder

TARGET  = blink
BUILD   = build
SRCS    = main.c startup.c
LDSCRIPT = linker.ld

CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size

CPU     = -mcpu=cortex-m4 -mthumb
CFLAGS  = $(CPU) -std=c11 -Wall -Wextra -Og -g3 -ffunction-sections -fdata-sections
LDFLAGS = $(CPU) -T $(LDSCRIPT) -nostdlib -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(TARGET).map

OBJS    = $(SRCS:%.c=$(BUILD)/%.o)

all: $(BUILD)/$(TARGET).elf $(BUILD)/$(TARGET).bin $(BUILD)/$(TARGET).hex

$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/$(TARGET).elf: $(OBJS) $(LDSCRIPT)
	$(CC) $(LDFLAGS) $(OBJS) -o $@
	$(SIZE) $@

$(BUILD)/$(TARGET).bin: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/$(TARGET).hex: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O ihex $< $@

$(BUILD):
	mkdir -p $(BUILD)

flash: $(BUILD)/$(TARGET).elf
	STM32_Programmer_CLI -c port=SWD -w $< -v -rst

clean:
	rm -rf $(BUILD)

.PHONY: all flash clean
