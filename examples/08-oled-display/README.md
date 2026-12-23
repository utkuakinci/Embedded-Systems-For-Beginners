# Displays: SSD1306 OLED

Draws text and a bar graph on a small **128 × 64 OLED** with an SSD1306 controller, connected over I2C. The picture is prepared in a **frame buffer** in RAM, then sent to the display in one transfer, five times per second.

It belongs to the lesson [Displays](../../08-sensors-and-actuators/displays.md).

## Wiring

Use a 128 × 64 module with **I2C** and 4 pins (GND, VCC, SCL, SDA). Modules with 6 or 7 pins are usually SPI versions.

| OLED module | Nucleo |
|-------------|--------|
| GND | GND |
| VCC | 3V3 (CN6) |
| SCL | D15 (PB8, CN5) |
| SDA | D14 (PB9, CN5) |

Optional: a potentiometer with its middle pin on **A0** (outer pins to 3V3 and GND) to move the bar. Without it, the A0 value wanders.

## Try It

After reset, the display shows:

```text
NUCLEO-F446RE

UPTIME   12            ← seconds since reset, twice as large

A0 2048
[██████████          ] ← the potentiometer as a bar
```

Turn the potentiometer: the number and the bar follow. In the debugger, `frames_sent` rises by 5 per second, and `errors` stays 0.

| Problem | Try |
|---------|-----|
| Nothing appears, `errors` rises | The module isn't at `0x3C`: change `OLED_ADDRESS` to `0x3D`. Run the [I2C scan example](../07-i2c-scan/README.md) to find out |
| The picture is upside down | In `oled_init`, replace `0xA1` with `0xA0` and `0xC8` with `0xC0` |
| The picture is garbled on a smaller module | It is probably a 128 × 32 module. Such modules usually need `0xA8, 0x1F` and `0xDA, 0x02` in `oled_init`, and `HEIGHT` set to 32. Check your module's documentation |

## Build and Flash

```bash
make          # build build/oled_display.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
