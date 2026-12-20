# I2C

Temperature sensors, motion sensors, small displays, clock chips: a lot of them use **I2C** (inter-integrated circuit, said "I squared C" or "I two C"). Two signal wires connect the microcontroller to many devices at once, and each device has its own address. This lesson explains what happens on those two wires, scans the bus for devices, and reads a register from a sensor.

## Topics Covered

- SDA, SCL, and pull-up resistors
- Addresses
- Start, stop, ACK, and NACK
- Scanning the bus
- Reading a sensor register

## In Simple Terms

I2C is a **classroom where the teacher calls students by number**. Everyone shares the same room (the two wires) and hears everything, but only the student whose number (**address**) is called answers: "here!" (**ACK**). Students don't speak unless asked, and two students with the same number cause confusion.

**Example:** a bus scan calls every number in turn. The temperature sensor answers "here!" at its own address, so you know the wiring works.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | I2C1 on **D14** (SDA) and **D15** (SCL) |
| An I2C module for 3.3 V (optional) | Any sensor or display board. Without one, the scan simply finds nothing |
| 2 × 4.7 kΩ resistors (only for a bare chip) | Pull-ups for SDA and SCL. Most module boards already have them |

## Wiring

| Module pin | Nucleo |
|------------|--------|
| VCC (or VIN) | 3V3 (CN6) |
| GND | GND |
| SDA | D14 (PB9, CN5) |
| SCL | D15 (PB8, CN5) |

---

## Two Wires for Many Devices

| Wire | Name | Job |
|------|------|-----|
| **SCL** | Serial clock | The controller sets the pace: one bit per clock pulse |
| **SDA** | Serial data | The bits themselves, in both directions, one side at a time |

The device that starts every transfer and drives the clock is the **controller** (older documents say *master*). The devices that answer are **targets** (*slaves*). On most buses, the microcontroller is the only controller.

Every device connects to the same two wires:

```mermaid
flowchart TB
    VCC["3.3 V"] --- RP1["4.7 kΩ"] --- SDA
    VCC --- RP2["4.7 kΩ"] --- SCL
    MCU["STM32<br/>controller"] --- SDA["SDA"]
    MCU --- SCL["SCL"]
    SDA --- T1["Temperature sensor<br/>address 0x48"]
    SCL --- T1
    SDA --- T2["Display<br/>address 0x3C"]
    SCL --- T2
```

### Why pull-up resistors?

Nobody on the bus ever drives a line **high**. Every device uses an [open-drain](../04-gpio-and-interrupts/gpio-output.md#push-pull-and-open-drain) output that can only pull the line **low** or let go. A [pull-up resistor](../01-electronics-basics/pull-up-and-pull-down.md) brings the line back to 3.3 V when everyone lets go.

This way, two devices can never fight: if one pulls low while another lets go, the line is simply low, and nothing is damaged.

The size of the resistor is a trade-off:

| Pull-up | Effect |
|---------|--------|
| Too large (40 kΩ, like the STM32's internal ones) | The line rises slowly. The edges are round, and fast clocks fail |
| About 4.7 kΩ | A common choice for 100 kHz and short wires |
| Too small (under 1 kΩ) | Every low level draws a lot of current, and some devices can't pull the line low enough |

If several modules have their own pull-ups, they are in parallel and the total resistance drops. With two or three modules that is usually fine.

### Speeds

| Mode | Clock | Notes |
|------|-------|-------|
| Standard mode | Up to 100 kHz | Supported by every device. Used in this lesson |
| Fast mode | Up to 400 kHz | Supported by most modern sensors and by I2C1–I2C3 of the STM32F446 |
| Fast mode plus | Up to 1 MHz | Only the separate FMPI2C peripheral of the STM32F446 (RM0390, chapter 23) |

---

## Addresses

Every target has a **7-bit address**, 0 to 127. It is usually fixed by the manufacturer, and many chips have one or two address pins to choose between a few values, so that two identical sensors can share a bus.

Addresses `0x00` to `0x07` and `0x78` to `0x7F` are reserved for special purposes. A scan checks `0x08` to `0x77`.

On the wire, the address is followed by one more bit that says which way the data goes:

```text
 bit:   7   6   5   4   3   2   1   0
      ┌───┬───┬───┬───┬───┬───┬───┬─────┐
      │      7-bit address        │ R/W │     R/W: 0 = write, 1 = read
      └───┴───┴───┴───┴───┴───┴───┴─────┘

 address 0x68:   0x68 << 1 = 0xD0 to write,   0xD0 | 1 = 0xD1 to read
```

> ⚠️ Some datasheets and libraries give the address already shifted, as "8-bit addresses" `0xD0` / `0xD1`. Others give the 7-bit address `0x68`. If a device never answers, check which form your code expects. The STM32 HAL wants the **shifted** form.

---

## Start, Stop, ACK, and NACK

Normally, SDA only changes while SCL is low. Two exceptions mark the beginning and end of a transfer:

- **START:** SDA falls while SCL is high. "Attention, everyone."
- **STOP:** SDA rises while SCL is high. "Done, the bus is free."

After every 8 bits, the receiver answers in a 9th clock pulse:

- **ACK:** it pulls SDA low. "Got it."
- **NACK:** it leaves SDA high. "Nobody here", "I can't take more", or, from the controller, "That was the last byte I want".

A controller writing one data byte to the device at address `0x68`:

```text
 START   address 0x68 = 110 1000   W   ACK    data byte    ACK   STOP
   ↓     1  1  0  1  0  0  0       0    0     d7 ... d0     0     ↑
 SDA falls                              ↑                       SDA rises
 while SCL                    pulled low by                     while SCL
 is high                      the target                        is high
```

Every bit takes one SCL clock pulse: 7 address bits, the R/W bit, and the ACK make 9 pulses, and so does each data byte.

| Piece | Sent by |
|-------|---------|
| START, address, R/W, STOP | Controller |
| ACK after the address | Target |
| Data bytes when writing | Controller, each answered by the target's ACK |
| Data bytes when reading | Target, each answered by the controller's ACK, the last one by a NACK |

> 💡 A target that needs more time can hold SCL low after a byte. The controller waits until it lets go. This is called **clock stretching**, and the STM32 handles it automatically.

---

## Setting Up I2C1 with Registers

```c
RCC_APB1ENR |= (1U << 21);                 /* I2C1EN */

/* PB8 = SCL, PB9 = SDA: alternate function 4, open-drain */
GPIOB_MODER  |= (2U << (8U * 2U)) | (2U << (9U * 2U));
GPIOB_OTYPER |= (1U << 8) | (1U << 9);
GPIOB_AFRH   |= (4U << 0) | (4U << 4);

I2C1_CR2   = 16U;                          /* FREQ: the APB1 clock in MHz */
I2C1_CCR   = 80U;                          /* 100 kHz */
I2C1_TRISE = 17U;                          /* maximum rise time */
I2C1_CR1   = (1U << 0);                    /* PE: I2C on */
```

> ⚠️ Forget `OTYPER`, and the pins drive high with full force: it breaks the "only pull low" rule of the bus.

The two timing values come from the APB1 clock, 16 MHz, so one clock cycle is 62.5 ns (RM0390, sections 24.6.8 and 24.6.9):

```text
CCR:    in standard mode, SCL is high for CCR cycles and low for CCR cycles
        100 kHz → 10 µs per period → 5 µs high = 5000 ns / 62.5 ns = 80

TRISE:  the longest rise time the standard allows, in cycles, plus 1
        1000 ns / 62.5 ns + 1 = 17
```

| Register | Field | Meaning | RM0390 |
|----------|-------|---------|--------|
| `I2C_CR1` | bit 0 `PE` | I2C on | 24.6.1 |
| `I2C_CR1` | bits 8, 9, 10 | `START`, `STOP`: send a start or stop condition. `ACK`: answer received bytes with ACK | 24.6.1 |
| `I2C_SR1` | bit 0 `SB` | The START condition has been sent | 24.6.6 |
| `I2C_SR1` | bit 1 `ADDR` | The address has been sent and acknowledged | 24.6.6 |
| `I2C_SR1` | bit 10 `AF` | Acknowledge failure: a NACK came back | 24.6.6 |
| `I2C_SR2` | bit 1 `BUSY` | Something is happening on the bus, or a line is stuck low | 24.6.7 |
| `I2C_DR` | bits 7:0 | The byte to send or the byte received | 24.6.5 |

---

## Scanning the Bus

A **scan** sends a START and an address, and checks for an ACK. If a target answers, a device with that address is connected. Then a STOP frees the bus for the next try:

```c
static uint32_t i2c_probe(uint8_t address)
{
    uint32_t acknowledged = 0U;

    I2C1_CR1 |= (1U << 8);                      /* START */
    while ((I2C1_SR1 & (1U << 0)) == 0U) { }    /* wait for SB */

    I2C1_DR = (uint32_t)address << 1;           /* address + write bit */

    while (1)
    {
        uint32_t status = I2C1_SR1;
        if ((status & (1U << 1)) != 0U)         /* ADDR: ACK */
        {
            (void)I2C1_SR2;                     /* reading SR1, then SR2 clears ADDR */
            acknowledged = 1U;
            break;
        }
        if ((status & (1U << 10)) != 0U)        /* AF: NACK */
        {
            I2C1_SR1 = ~(1U << 10);             /* cleared by writing 0 */
            break;
        }
    }

    I2C1_CR1 |= (1U << 9);                      /* STOP */
    return acknowledged;
}
```

The [I2C scan example](../examples/07-i2c-scan/README.md) calls it for every address from `0x08` to `0x77` and prints the results to the serial terminal. It also adds timeouts, so that a broken bus can't hang the program in one of the waiting loops.

Running a scan is the first step with any new module: if the expected address shows up, the wiring, power, and pull-ups are fine.

---

## Reading a Sensor Register

Most I2C sensors work like a small memory: numbered **registers** hold settings and measurements. Reading one takes two steps in one transfer:

1. **Write** the register number to the sensor.
2. **Read** the value back, after a **repeated START**: a new START without a STOP before it, so that no other controller can take the bus in between.

```text
 controller: START  addr+W       reg        RESTART  addr+R              NACK  STOP
 target:                    ACK        ACK                  ACK   data
```

A common example is the identification register that many sensors have, often called `WHO_AM_I`. It always holds the same value, so reading it proves that you are talking to the right chip. For the MPU-6050 motion sensor at address `0x68`, register `0x75` contains `0x68`.

### With the HAL

The HAL does the whole sequence in one call:

```c
uint8_t who_am_i = 0U;

HAL_StatusTypeDef status = HAL_I2C_Mem_Read(&hi2c1,
                                            0x68 << 1,              /* shifted address */
                                            0x75,                   /* register */
                                            I2C_MEMADD_SIZE_8BIT,   /* register numbers are 1 byte */
                                            &who_am_i, 1,           /* read 1 byte */
                                            100);                   /* timeout in ms */

if ((status == HAL_OK) && (who_am_i == 0x68))
{
    /* the sensor is there and answers correctly */
}
```

`HAL_I2C_Mem_Write` writes a register the same way, for example to wake a sensor up or change its range. `HAL_I2C_IsDeviceReady(&hi2c1, address << 1, 1, 10)` does what one step of the scan does.

To set this up in CubeMX:

1. Click **PB8** and choose **I2C1_SCL**, click **PB9** and choose **I2C1_SDA**. CubeMX might suggest other pins first.
2. In *Connectivity → I2C1*, choose **I2C** mode. The default is standard mode at 100 kHz.
3. Generate the code.

### With registers

Reading with registers takes more care than writing. The STM32F4 I2C must be told **before** the last byte arrives that it should answer with a NACK and send a STOP. For a single byte, `ACK` must be cleared even before `ADDR` is cleared (RM0390, section 24.3.3, "Closing the communication"). Get the order wrong, and the bus hangs.

That is why most projects use the HAL or a tested driver for reading. [Sensors](../08-sensors-and-actuators/sensors.md) reads a real I2C sensor, and [Writing a Driver](../08-sensors-and-actuators/writing-a-driver.md) hides these details behind a few clear functions.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The scan finds nothing | SDA and SCL swapped, no power to the module, or no pull-ups |
| `BUSY` is set and every transfer hangs | A line is held low: missing pull-ups, a short, or a target stuck in the middle of a transfer after a reset |
| The device answers in the scan but not in your code | The address is shifted twice or not at all |
| Two identical sensors don't work together | They have the same address: change it with the address pin |
| Works at 100 kHz, fails at 400 kHz | Pull-ups too weak or wires too long |
| The sensor works on 5 V but not with the Nucleo | It is a 5 V module, or its pull-ups go to 5 V |

---

## Try It Yourself

1. Run the [I2C scan example](../examples/07-i2c-scan/README.md) with a module. Find its address in the datasheet first, then compare.
2. Disconnect the module's SDA wire and scan again. Then connect SDA to GND through a wire and scan. What does the program report in each case?
3. Change the bus to 400 kHz fast mode. Read `I2C_CCR` in RM0390, section 24.6.8, and calculate the new values.
4. Print the scan as a table, 16 addresses per row, with `--` for no answer, like the Linux tool `i2cdetect`.
5. With a CubeIDE project and the HAL, read your sensor's identification register and print it over the [UART](uart.md).

---

⬅️ [Previous: UART](uart.md) | [⬆️ Communication Protocols](README.md) | [Next: SPI](spi.md) ➡️
