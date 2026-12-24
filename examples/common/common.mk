# Shared build rules for the examples. An example Makefile sets TARGET and SRCS,
# then includes this file:
#
#   TARGET = button
#   SRCS   = main.c
#   include ../common/common.mk
#
# SRCS may also list C++ files (.cpp). They are compiled with arm-none-eabi-g++,
# without exceptions, RTTI, or the C++ standard library (module 09).
#
#   make        build build/$(TARGET).elf, .bin and .hex
#   make flash  flash it with STM32CubeProgrammer
#   make clean  delete the build folder

# A Makefile outside examples/ sets COMMON to the path of this folder, then
# includes $(COMMON)/common.mk (the projects do).
COMMON  ?= ../common
BUILD    = build
# An example may set LDSCRIPT to its own linker script (the bootloader examples do).
LDSCRIPT ?= $(COMMON)/linker.ld
ALLSRCS  = $(SRCS) $(COMMON)/startup.c

CC       = arm-none-eabi-gcc
CXX      = arm-none-eabi-g++
OBJCOPY  = arm-none-eabi-objcopy
SIZE     = arm-none-eabi-size

# An example may set CPU, INCLUDES, and LDLIBS before including this file (FreeRTOS does).
CPU     ?= -mcpu=cortex-m4 -mthumb
CFLAGS   = $(CPU) -std=c11 -Wall -Wextra -Og -g3 -ffunction-sections -fdata-sections $(INCLUDES)
CXXFLAGS = $(CPU) -std=c++17 -Wall -Wextra -Og -g3 -ffunction-sections -fdata-sections \
           -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit $(INCLUDES)
LDFLAGS  = $(CPU) -T $(LDSCRIPT) -nostdlib -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(TARGET).map
# libgcc: the compiler's helper functions, for example 64-bit division (__aeabi_uldivmod).
# Not the C library: only the helpers a program really calls are linked in.
LDLIBS  ?= -lgcc

OBJS     = $(addprefix $(BUILD)/,$(notdir $(patsubst %.cpp,%.o,$(ALLSRCS:.c=.o))))
vpath %.c $(sort $(dir $(ALLSRCS)))

all: $(BUILD)/$(TARGET).elf $(BUILD)/$(TARGET).bin $(BUILD)/$(TARGET).hex

$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD)/$(TARGET).elf: $(OBJS) $(LDSCRIPT)
	$(CC) $(LDFLAGS) $(OBJS) $(LDLIBS) -o $@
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
