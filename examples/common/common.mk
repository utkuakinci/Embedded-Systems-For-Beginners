# Shared build rules for the examples. An example Makefile sets TARGET and SRCS,
# then includes this file:
#
#   TARGET = button
#   SRCS   = main.c
#   include ../common/common.mk
#
#   make        build build/$(TARGET).elf, .bin and .hex
#   make flash  flash it with STM32CubeProgrammer
#   make clean  delete the build folder

COMMON   = ../common
BUILD    = build
LDSCRIPT = $(COMMON)/linker.ld
ALLSRCS  = $(SRCS) $(COMMON)/startup.c

CC       = arm-none-eabi-gcc
OBJCOPY  = arm-none-eabi-objcopy
SIZE     = arm-none-eabi-size

CPU      = -mcpu=cortex-m4 -mthumb
CFLAGS   = $(CPU) -std=c11 -Wall -Wextra -Og -g3 -ffunction-sections -fdata-sections
LDFLAGS  = $(CPU) -T $(LDSCRIPT) -nostdlib -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(TARGET).map

OBJS     = $(addprefix $(BUILD)/,$(notdir $(ALLSRCS:.c=.o)))
vpath %.c $(sort $(dir $(ALLSRCS)))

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
