TARGET   = temperature_display
# The I2C, TMP102, and UART drivers come unchanged from the module 08 example
DRIVERS  = ../../examples/08-temperature-sensor
SRCS     = main.c oled.c $(DRIVERS)/i2c.c $(DRIVERS)/tmp102.c $(DRIVERS)/uart.c
INCLUDES = -I$(DRIVERS)
COMMON   = ../../examples/common

include $(COMMON)/common.mk
