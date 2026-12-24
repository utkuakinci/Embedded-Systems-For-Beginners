# Build rules for the FreeRTOS examples (module 10). An example Makefile includes
# this file before the shared rules:
#
#   TARGET = rtos_tasks
#   SRCS   = main.c
#   include ../freertos/freertos.mk
#   include ../common/common.mk

FREERTOS = ../freertos
KERNEL   = $(FREERTOS)/kernel
PORT     = $(KERNEL)/portable/GCC/ARM_CM4F

# The ARM_CM4F port saves the FPU registers on a task switch, so it needs the
# hardware FPU calling convention. startup.c switches the FPU on (__ARM_FP).
CPU      = -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16

SRCS    += $(KERNEL)/tasks.c $(KERNEL)/queue.c $(KERNEL)/list.c $(KERNEL)/timers.c \
           $(PORT)/port.c $(KERNEL)/portable/MemMang/heap_4.c $(FREERTOS)/hooks.c

INCLUDES = -I$(FREERTOS) -I$(KERNEL)/include -I$(PORT)

# FreeRTOS uses memcpy() and memset(): take them from newlib-nano's C library.
LDLIBS   = -lc_nano -lgcc
