# Project: Temperature Display

Read a temperature sensor and show the value on a small display. Once per second, the program reads a TMP102 sensor and draws the temperature, the lowest and highest values, and a graph of the last two minutes on an SSD1306 OLED. It prints the same values to the serial terminal and lights LD2 as an alarm when it gets too warm. Both chips share **one I2C bus**, and the project reuses the drivers from module 08 without changing a line.

**Do this after:** [08. Sensors & Actuators](../../08-sensors-and-actuators/README.md)

## Goals

- Read a sensor over I2C
- Show the value on a display
- Print the same value over UART

## In Simple Terms

An I2C bus is like a hotel corridor with numbered rooms. The microcontroller is the receptionist who walks down the corridor and knocks on one door at a time: room 0x48 is the sensor, room 0x3C is the display. Everyone shares the same corridor, but only the room whose number was called opens the door.

**Example:** To get the temperature, the receptionist knocks on 0x48 and asks for the temperature register. To update the picture, it knocks on 0x3C and hands over 1025 bytes. The sensor hears that knock too, but ignores it: it isn't its number.

---

## Hardware Needed

| Part | Quantity | Note |
|------|----------|------|
| Nucleo-F446RE | 1 | |
| TMP102 breakout board | 1 | As in [Sensors](../../08-sensors-and-actuators/sensors.md) |
| SSD1306 OLED module, 128 × 64, I2C | 1 | 4 pins: GND, VCC, SCL, SDA. As in [Displays](../../08-sensors-and-actuators/displays.md) |
| Breadboard and jumper wires | | |

## Wiring

Both boards connect to the same four lines. Put SDA and SCL in two breadboard rows and plug both boards in there.

```
   Nucleo                  TMP102            OLED
   3V3 (CN6) ──┬────────── VCC ─────┬─────── VCC
   GND ────────┼────────── GND ─────┼─────── GND
   D15 (PB8) ──┼── SCL ─── SCL ─────┼─────── SCL
   D14 (PB9) ──┴── SDA ─── SDA ─────┴─────── SDA
                           ADD0 ── GND   (address 0x48)
```

| Line | Nucleo | TMP102 board | OLED module |
|------|--------|--------------|-------------|
| Power | 3V3 (CN6) | VCC (V+) | VCC |
| Ground | GND | GND | GND |
| Clock | D15 (PB8, CN5) | SCL | SCL |
| Data | D14 (PB9, CN5) | SDA | SDA |
| Address | | ADD0 to GND | |

| Device | 7-bit address | Source |
|--------|---------------|--------|
| TMP102 | `0x48` with ADD0 on GND | TMP102 datasheet, Table 6-4 |
| SSD1306 | `0x3C`, on some modules `0x3D` | SSD1306 datasheet, section 8.1.5 |

> 💡 Most breakout boards have their own pull-up resistors on SDA and SCL. With two boards, both sets are in parallel, which makes the pull-up stronger. For two boards and short wires that is fine ([I2C](../../07-communication/i2c.md), "Why pull-up resistors?").

## Files

| File | Job |
|------|-----|
| [main.c](main.c) | What the program does: schedule, alarm, screen layout, text output |
| [oled.h](oled.h), [oled.c](oled.c) | The display driver: frame buffer, text, sending the picture |
| [i2c.c](../../examples/08-temperature-sensor/i2c.c), [tmp102.c](../../examples/08-temperature-sensor/tmp102.c), [uart.c](../../examples/08-temperature-sensor/uart.c) | From the [module 08 example](../../examples/08-temperature-sensor/README.md), **used unchanged** |

The [Makefile](Makefile) builds the module 08 drivers straight from their folder:

```make
DRIVERS  = ../../examples/08-temperature-sensor
SRCS     = main.c oled.c $(DRIVERS)/i2c.c $(DRIVERS)/tmp102.c $(DRIVERS)/uart.c
INCLUDES = -I$(DRIVERS)
```

This is the payoff of [Writing a Driver](../../08-sensors-and-actuators/writing-a-driver.md): `tmp102.c` only calls `i2c_write()` and `i2c_read()`, so it works next to a display it has never heard of. The new `oled.c` follows the same rule, so `main.c` contains no register address of the I2C peripheral at all.

```mermaid
flowchart TD
    M[main.c] --> T[tmp102.c]
    M --> O[oled.c]
    M --> U[uart.c]
    T --> I[i2c.c]
    O --> I
    I --> H[I2C1: PB8, PB9]
    U --> H2[USART2: PA2]
```

## How It Works

### The Screen

```
   x: 0                                   127
y: 0   TEMPERATURE                  ALARM      <- scale 1, ALARM only while too warm
  12   23.56                         C         <- scale 3: 18 x 24 pixels per character
  34   MIN 21.50       MAX 24.12               <- scale 1
  44   ......''''''.........'''''''            <- graph, 20 pixels high,
  63                                              one column per second
```

Drawing functions only change the **frame buffer**, 1024 bytes in RAM. Nothing appears until `oled_show()` sends the whole buffer. So the program can clear the screen and draw everything again each second without flicker.

### One Transfer With the Control Byte in Front

Each I2C transfer to the SSD1306 begins with a **control byte**: `0x00` means "commands follow", `0x40` means "picture data follows". The module 08 driver only has `i2c_write(address, data, length)`, which sends one array. So `oled.c` keeps the control byte in front of the picture, in the same array:

```c
static uint8_t buffer[1U + 1024U];               /* buffer[0] = 0x40, set in oled_init() */
static uint8_t *const frame = &buffer[1];        /* the picture */

i2c_write(OLED_ADDRESS, buffer, sizeof(buffer)); /* 0x40, then 1024 bytes */
```

No copy, no second function in the I2C driver. The command lists in `oled_init()` start with `0x00` for the same reason.

> 💡 Why not `buffer[...] = { CONTROL_DATA }`? A variable with an initial value goes into `.data`, and the startup code copies its initial values from flash ([Startup Code & Linker Script](../../03-toolchain-and-setup/startup-and-linker-script.md)). For this array, that means 1025 bytes of flash, almost all zeros. The first version of this project did exactly that. Moving the assignment into `oled_init()` put the buffer into `.bss`, which costs no flash, and CI measured the difference:
>
> | Version | text | data | bss | Flash (text + data) |
> |---------|------|------|-----|---------------------|
> | `= { CONTROL_DATA }` | 3560 | 1036 | 280 | 4596 bytes |
> | `buffer[0] = CONTROL_DATA;` in `oled_init()` | 3568 | 12 | 1308 | 3580 bytes |

At 100 kHz, each byte takes 9 clock cycles (8 bits and the ACK), so the picture takes about (1 + 1025) × 9 / 100 000 ≈ **92 ms**. That is fine once per second. For faster updates, the I2C driver could run at 400 kHz: both chips allow it (TMP102 datasheet, section 6.3.2; SSD1306 datasheet, Table 13-6, clock cycle at least 2.5 µs).

### An Exact Rhythm

```c
uint32_t next_reading = ms_ticks;

while (1)
{
    while ((int32_t)(ms_ticks - next_reading) < 0)   /* wait for the planned moment */
    {
    }
    next_reading += PERIOD_MS;                       /* plan the next one */

    /* read, print, draw: about 100 ms */
}
```

`wait_ms(1000)` after the work would make each period 1000 ms **plus** the time of the work, about 1.1 s, and the graph would slowly lose time. Adding 1000 to the **planned** time keeps the period at exactly 1000 ms, however long the work takes, as long as it takes less than a period.

The TMP102 measures 4 times per second by itself (default conversion rate, datasheet Table 6-5), so each reading is at most 250 ms old.

### An Alarm That Doesn't Flicker

A single limit at 30.00 °C would make the alarm switch on and off with every bit of sensor noise while the temperature hovers around 30. Two limits fix that: **hysteresis**.

```
 temperature
   30.00 ─ ─ ─ ─ ─ ─ ─ ─ ─ ─/\─/\─ ─ ─ ─ ─ ─ ─   ALARM_ON
                   /\/\/\/    \/  \
   29.00 ─ ─ ─ ─ ─/─ ─ ─ ─ ─ ─ ─ ─ \─ ─ ─ ─ ─ ─   ALARM_OFF
                 /                  \
 alarm  ________________________/‾‾‾‾‾‾‾‾‾\____
                                ^ on      ^ off
```

```c
if ((alarm == 0U) && (value >= ALARM_ON))       /* 30.00 C */
{
    alarm = 1U;
}
else if ((alarm != 0U) && (value < ALARM_OFF))  /* 29.00 C */
{
    alarm = 0U;
}
```

Between 29.00 and 30.00 °C, the alarm keeps whatever state it had. A thermostat works the same way, otherwise the heating would click on and off many times per minute.

### The Graph

`history[]` holds the last 128 readings, oldest first, one per pixel column. Before drawing, the program finds the lowest and highest values in it and stretches that range over the 20 pixels of the graph. If the range is smaller than 1 °C, it uses 1 °C, so that 0.06 °C of noise doesn't fill the whole height.

Temperatures are kept as **hundredths of a degree** in integers (2356 = 23.56 °C), as the TMP102 driver returns them. No floating point is needed, and one function, `format_centi()`, turns them into text for both the display and the terminal.

### When Something Is Missing

| Situation | What happens |
|-----------|--------------|
| No sensor at start-up | Message on the terminal, then `SENSOR ERROR` on the display every second. Plug the sensor in, and readings appear |
| Sensor fails later | `sensor_errors` counts, the display shows `SENSOR ERROR`, the graph keeps its old values |
| No display | Message at start-up, `display_errors` counts, the terminal output keeps working |

Every I2C function in the module 08 driver gives up after a timeout instead of hanging, so a missing chip never freezes the program.

## Build and Flash

```bash
make          # build build/temperature_display.elf
make flash    # flash with STM32CubeProgrammer
```

> ✅ Built automatically by GitHub Actions, which also checks the SysTick vector and reports the size of the 1025-byte buffer. That proves that it compiles and links, not that it runs: test it on your board.

## Try It

1. Open the serial terminal at 115200 baud ([UART](../../07-communication/uart.md)). Each second, a line appears:
   ```
   23.56 C   min 23.50   max 23.62
   ```
2. Hold the sensor between two fingers. The value climbs, `MAX` follows, and the graph rises at the right edge.
3. To test the alarm without a heat gun, set `ALARM_ON` to 1 °C above room temperature and `ALARM_OFF` 0.5 °C below that. Warm the sensor: LD2 and `ALARM` come on, and only go off after it has cooled clearly.
4. Pull the sensor's SDA wire while it runs: `SENSOR ERROR` appears. Plug it back: readings continue.

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| Terminal works, display stays black | Display at `0x3D` instead of `0x3C`: change `OLED_ADDRESS` in `oled.h`. Or an SPI module with 6 or 7 pins |
| Display works, `no TMP102 at 0x48` | ADD0 not connected to GND, so the address is different (Table 6-4) |
| Neither works, `I2C_BUSY` | SDA and SCL swapped, or a board without power holds the lines low |
| Picture upside down | Some modules are mounted the other way: change `0xA1, 0xC8` to `0xA0, 0xC0` in `oled_init()` (SSD1306 datasheet, 10.1.8 and 10.1.14) |
| Readings come every 1.1 s | `wait_ms(PERIOD_MS)` used instead of the planned time `next_reading` |
| The alarm flickers | `ALARM_OFF` equal to `ALARM_ON`: no hysteresis left |

## Try It Yourself

1. Show the temperature in °F as well. Stay in integers: °F × 100 = °C × 100 × 9 / 5 + 3200.
2. Add a second TMP102 with ADD0 on 3V3 (address `0x49`) and show both values. What has to change in `tmp102.c`, whose address is stored in one variable?
3. Use B1 to switch the graph between the last 2 minutes and the last hour (one point per 28 s).
4. Run the I2C bus at 400 kHz and measure how long `oled_show()` takes, with a [timing pin](../../12-debugging/logic-analyzer.md) or the SysTick counter.
5. Only send the parts of the screen that changed. How much faster does an update get?

---

[⬆️ Projects](../README.md) | [🏠 Home](../../README.md)
