# Writing a Driver

Until now, most examples kept everything in one `main.c`: register addresses, bit numbers, timing, and the program's actual job, all mixed together. That works for 100 lines. For a real project, with several sensors, a display, and a motor, it becomes impossible to read. A **driver** puts everything about one device into its own file, behind a few clear functions. This lesson takes apart the [temperature sensor example](../examples/08-temperature-sensor/README.md), which is built this way.

## Topics Covered

- Splitting a driver into `.h` and `.c` files
- Designing a small interface
- Reading the register map
- Error handling and timeouts
- Keeping the driver independent of the board

## In Simple Terms

A driver is a **waiter**. You order "the soup" and don't need to know which pot it's in or how hot the stove is. The **menu** (the header file) lists what you can order, and the kitchen can be rebuilt without changing the menu.

**Example:** `main.c` calls `temp_sensor_read(&temperature)`. Swap the sensor for another model, and only the driver changes.

---

## Hardware Needed

The same as for [Sensors](sensors.md#hardware-needed): a Nucleo-F446RE and a TMP102 board, wired as described there.

---

## Layers

The temperature sensor example has four parts. Each one only talks to the layer directly below it:

```mermaid
flowchart TB
    M["main.c<br/>what the program does:<br/>read, keep min and max, print"]
    T["tmp102.c<br/>the sensor: which register,<br/>how to convert it into °C"]
    U["uart.c<br/>text output"]
    I["i2c.c<br/>I2C1 transfers, timeouts"]
    R["Registers of the STM32"]
    M --> T
    M --> U
    T --> I
    I --> R
    U --> R
```

| File | Knows about | Doesn't know about |
|------|-------------|--------------------|
| `main.c` | Temperatures, what to print, how often | Registers, I2C, pointer registers |
| `tmp102.c` | The TMP102's registers and data format | Which pins or which I2C peripheral are used |
| `i2c.c` | The STM32's I2C1 registers and pins | What a temperature is |
| `uart.c` | The STM32's USART2 registers and pins | What it prints |

Look at the main loop: no register address, no bit number. It reads like a description of the program:

```c
if (tmp102_read_centi_celsius(&value) == I2C_OK)
{
    print_centi(value);
}
```

---

## Header and Source Files

Every driver has two files:

| File | Contains | Read by |
|------|----------|---------|
| `tmp102.h`, the **header** | What you can use: function declarations, types, constants | Everyone who uses the driver |
| `tmp102.c`, the **source** | How it works: the function bodies, private helpers, private data | Only the compiler, and whoever maintains the driver |

The header of the TMP102 driver:

```c
#ifndef TMP102_H
#define TMP102_H

#include <stdint.h>
#include "i2c.h"

#define TMP102_ADDRESS_GND  0x48U
#define TMP102_ADDRESS_VCC  0x49U
#define TMP102_ADDRESS_SDA  0x4AU
#define TMP102_ADDRESS_SCL  0x4BU

i2c_status_t tmp102_init(uint8_t address);
i2c_status_t tmp102_read_centi_celsius(int32_t *centi_celsius);

#endif
```

- **Include guard.** `#ifndef TMP102_H` ... `#endif` makes sure the content is only seen once, even if several files include the header.
- **Only what users need.** Two functions and the four possible addresses. The register numbers stay in the `.c` file.

In the source file, everything that isn't part of the interface is `static`. A `static` function or variable at file level is only visible in that file ([C Basics](../00-prerequisites/c-basics.md#static-keep-it-or-keep-it-private)):

```c
#include "tmp102.h"

#define REG_TEMPERATURE     0x00U          /* private: only this file needs them */
#define REG_CONFIGURATION   0x01U

static uint8_t device_address = TMP102_ADDRESS_GND;

static i2c_status_t read_register(uint8_t reg, uint16_t *value)
{
    /* ... */
}
```

Nobody outside can call `read_register` or change `device_address` by mistake. You can rename or rewrite them later without touching any other file.

### Building several files

Every `.c` file is compiled on its own into an object file, and the linker joins them ([The Build Process](../03-toolchain-and-setup/build-process.md#object-files-chapters-with-blanks)). The example's Makefile lists all of them:

```make
TARGET = temperature_sensor
SRCS   = main.c i2c.c tmp102.c uart.c
```

The header is how `main.c` knows that `tmp102_read_centi_celsius` exists and which arguments it takes, before the linker finds its code in `tmp102.o`.

---

## Designing the Interface

The interface is the part that is hard to change later: every user depends on it. A few rules make it easy to use correctly:

| Rule | In the TMP102 driver |
|------|----------------------|
| **Few functions**, each doing one complete job | `init` and `read`. No `set_pointer` that the user must remember to call first |
| **A prefix** on every public name, so names from different drivers never clash | `tmp102_`, `TMP102_` |
| **The unit in the name** when a number has one | `read_centi_celsius`: nobody has to guess whether 2356 means 23.56 °C or 2356 °C |
| **A status as the return value**, the result through a pointer | `i2c_status_t tmp102_read_centi_celsius(int32_t *centi_celsius)` |
| **Fixed-width types** | `int32_t`, `uint8_t`: the same size on every compiler |

Compare that with a "bad" interface:

```c
uint16_t tmp_rd(uint8_t r);                /* which register? what unit? what if it fails? */
```

### Status codes

Returning a status lets the caller decide what to do when something goes wrong:

```c
typedef enum
{
    I2C_OK = 0,
    I2C_NACK,        /* no device answered at this address */
    I2C_TIMEOUT,     /* a step didn't finish in time */
    I2C_BUSY         /* SDA or SCL is held low */
} i2c_status_t;
```

The example's `main.c` prints a different hint for each code. A different program might retry, use the last good value, or switch on a warning LED. The driver shouldn't decide that.

---

## From the Datasheet to Code

Writing a driver starts with the datasheet. Turn its tables into named constants, and its formulas into small functions:

| Datasheet (TMP102, SBOS397) | Code |
|-----------------------------|------|
| Table 6-4: address pin and target addresses | `TMP102_ADDRESS_GND` ... `TMP102_ADDRESS_SCL` in the header |
| Table 6-7: pointer addresses | `REG_TEMPERATURE`, `REG_CONFIGURATION` in the `.c` file |
| 6.3.5: write the pointer, then read two bytes, most significant first | `read_register()` |
| Tables 6-8, 6-9 and 6.3.1: 12-bit two's complement, 0.0625 °C per step | The conversion in `tmp102_read_centi_celsius()` |

Comment each constant with where it comes from. When something doesn't work, the comment leads you straight back to the right page:

```c
/* Pointer register values (datasheet, Table 6-7) */
#define REG_TEMPERATURE     0x00U
#define REG_CONFIGURATION   0x01U
```

For registers with bit fields, give every field a name too:

```c
/* Configuration register, byte 2 (datasheet, Table 6-11) */
#define CONFIG_EM           (1U << 4)      /* extended mode: 13 bits, for temperatures above 128 °C */
#define CONFIG_CR_SHIFT     6U             /* conversion rate: 0.25, 1, 4, or 8 Hz */
```

---

## Error Handling and Timeouts

Hardware fails: a wire comes loose, a sensor breaks, a cable picks up a spike. A driver must never hang the whole program because of that.

The most dangerous line in firmware is a wait without an end:

```c
while ((I2C1_SR1 & SR1_SB) == 0U) { }      /* forever, if the bus is broken */
```

`i2c.c` wraps every wait in a helper with a limit, and also stops early on a NACK:

```c
static i2c_status_t wait_sr1(uint32_t flag)
{
    for (uint32_t t = 0U; t < TIMEOUT; t++)
    {
        uint32_t status = I2C1_SR1;

        if ((status & flag) != 0U)
        {
            return I2C_OK;
        }
        if ((status & SR1_AF) != 0U)
        {
            I2C1_SR1 = ~SR1_AF;
            return I2C_NACK;
        }
    }
    return I2C_TIMEOUT;
}
```

After an error, the driver also **cleans up**: it sends a STOP, so that the bus is free for the next try. Errors travel up through the layers unchanged: `i2c_read` returns `I2C_NACK`, `tmp102_read_centi_celsius` passes it on, and `main.c` decides.

> 💡 The timeout here counts loop passes, a rough "a few milliseconds". A cleaner version measures real time with SysTick or a timer, so that it doesn't change when the clock speed changes.

---

## Keeping the Driver Independent of the Board

`tmp102.c` includes only `tmp102.h` and, through it, `i2c.h`. It has **no register addresses, no pin numbers, no clock settings**. That pays off when something changes:

| Change | Files to edit |
|--------|---------------|
| The sensor moves to I2C2 on other pins | Only `i2c.c` |
| The project moves to another STM32, or to a different microcontroller | Only `i2c.c` and `uart.c` |
| The project uses the HAL instead of registers | Only `i2c.c`, see below |
| The TMP102 is replaced by a different sensor | A new driver next to `tmp102.c`, and one line in `main.c` |

### The same interface on the HAL

Here is `i2c.c` rewritten on top of the HAL. `tmp102.c` and `main.c` stay exactly as they are:

```c
#include "i2c.h"
#include "main.h"                          /* CubeMX: declares hi2c1 and the HAL */

extern I2C_HandleTypeDef hi2c1;

static i2c_status_t from_hal(HAL_StatusTypeDef status)
{
    if (status == HAL_OK)      { return I2C_OK; }
    if (status == HAL_TIMEOUT) { return I2C_TIMEOUT; }
    if (status == HAL_BUSY)    { return I2C_BUSY; }
    return I2C_NACK;                       /* HAL_ERROR: usually no acknowledge */
}

void i2c_init(void)
{
    /* CubeMX's MX_I2C1_Init() has already done this */
}

i2c_status_t i2c_write(uint8_t address, const uint8_t *data, uint32_t length)
{
    return from_hal(HAL_I2C_Master_Transmit(&hi2c1, (uint16_t)(address << 1),
                                            (uint8_t *)data, (uint16_t)length, 10));
}

i2c_status_t i2c_read(uint8_t address, uint8_t *data, uint32_t length)
{
    return from_hal(HAL_I2C_Master_Receive(&hi2c1, (uint16_t)(address << 1),
                                           data, (uint16_t)length, 10));
}
```

The HAL itself is a set of drivers for the STM32's peripherals. Your own drivers for external devices sit on top of it.

### More than one sensor

The TMP102 driver keeps the address in one `static` variable, so it supports one sensor. For two sensors on the same bus, move that state into a struct that the caller owns, and pass it to every function:

```c
typedef struct
{
    uint8_t address;
} tmp102_t;

i2c_status_t tmp102_init(tmp102_t *sensor, uint8_t address);
i2c_status_t tmp102_read_centi_celsius(const tmp102_t *sensor, int32_t *centi_celsius);
```

```c
tmp102_t inside, outside;

tmp102_init(&inside,  TMP102_ADDRESS_GND);
tmp102_init(&outside, TMP102_ADDRESS_VCC);
```

The struct is often called a **handle**. The HAL works the same way: `hi2c1` and `htim3` are handles.

---

## A Checklist for a New Driver

1. Read the datasheet: address, registers, data format, timing, start-up time.
2. Write the header first: which few functions does a user need? Which units?
3. Put datasheet tables into named constants, with the table number in a comment.
4. Implement on top of a bus interface (`i2c.h`, `spi.h`), never directly on the STM32's registers.
5. Give every wait a timeout, and return a status from every function that can fail.
6. Test it with a small `main.c` that prints raw values first, then converted ones.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| `undefined reference to 'tmp102_init'` | The `.c` file isn't listed in the Makefile's `SRCS` |
| `multiple definition of ...` | A function or variable is *defined* in a header that several files include. Headers only *declare* |
| Two drivers' helper functions clash | Private helpers aren't `static` |
| The program hangs when a sensor is unplugged | A wait loop without a timeout |
| A small change to one device needs edits in many files | Register details leaked out of the driver into `main.c` |
| The driver can't be used for a second sensor | Its state is in a file-level variable instead of a handle |

---

## Try It Yourself

1. In the [temperature sensor example](../examples/08-temperature-sensor/README.md), find every line that touches a register. Are they all in `i2c.c` and `uart.c`?
2. Add `tmp102_set_rate(uint8_t rate)` to the driver to change the conversion rate (configuration register, CR1 and CR0). What does the header need, and what stays private?
3. Change the TMP102 driver to use a handle, as shown above, and read two sensors at different addresses.
4. Split the [OLED example](../examples/08-oled-display/README.md) into `ssd1306.c` (start-up, sending frames), `gfx.c` (drawing into the frame buffer), and `main.c`. Reuse `i2c.c` from the temperature example.
5. Make the I2C timeout use SysTick milliseconds instead of loop passes. Which files change?

---

⬅️ [Previous: Displays](displays.md) | [⬆️ Sensors & Actuators](README.md)
