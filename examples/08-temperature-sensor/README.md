# Sensors: TMP102 Temperature

Reads a **TMP102** temperature sensor over I2C and prints the temperature to the serial terminal once per second, with the lowest and highest values since reset. The code is split into small drivers: one file per job.

It belongs to the lessons [Sensors](../../08-sensors-and-actuators/sensors.md) and [Writing a Driver](../../08-sensors-and-actuators/writing-a-driver.md).

## Wiring

A TMP102 breakout board runs on 1.4 V to 3.6 V, so it connects directly to the Nucleo:

| TMP102 board | Nucleo |
|--------------|--------|
| VCC (V+) | 3V3 (CN6) |
| GND | GND |
| SDA | D14 (PB9, CN5) |
| SCL | D15 (PB8, CN5) |
| ADD0 | GND: address `0x48` |

Most breakout boards have pull-up resistors on SDA and SCL. For a bare chip, add 4.7 kΩ from each line to 3.3 V.

## Files

| File | Job |
|------|-----|
| [main.c](main.c) | What the program does. No register addresses |
| [tmp102.h](tmp102.h), [tmp102.c](tmp102.c) | The sensor: which register to read and how to turn it into °C |
| [i2c.h](i2c.h), [i2c.c](i2c.c) | I2C1 transfers with timeouts |
| [uart.h](uart.h), [uart.c](uart.c) | Text output to the serial terminal |

## Try It

Open a serial terminal at **115200 baud** (see the [UART echo example](../07-uart-echo/README.md)) and press reset (B2):

```text
TMP102 temperature sensor
temperature 23.56 C   (lowest 23.56, highest 23.56)
temperature 23.62 C   (lowest 23.56, highest 23.62)
```

Put a finger on the sensor: the temperature rises within a few seconds. In the debugger, `temperature`, `lowest`, and `highest` hold the same values in hundredths of a degree.

If the sensor doesn't answer, the program says why: no answer at the address, a timeout, or a bus held low.

## Build and Flash

```bash
make          # build build/temperature_sensor.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
