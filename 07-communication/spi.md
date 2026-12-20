# SPI

When I2C is too slow, for example for a display, an SD card, or a fast sensor, **SPI** (serial peripheral interface) takes over. It uses more wires than I2C, but its clock can run at many megahertz, and data flows in both directions at once. This lesson explains the four SPI signals and the four clock modes, sets up SPI1, and tests it with a single jumper wire.

## Topics Covered

- SCK, MOSI, MISO, and CS
- Clock polarity and phase (modes 0 to 3)
- Full-duplex transfers
- SPI and I2C compared

## In Simple Terms

SPI is like **swapping cards across a table to a steady beat**. On every beat of the **clock**, each side hands over one card and receives one. With several partners at the table, you tap one on the shoulder (**chip select**) to show whose turn it is. It is usually faster than I2C, but each partner normally needs its own chip-select wire.

**Example:** to read one byte from a sensor, you also have to send one, often a meaningless dummy byte, because cards are always swapped.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | SPI1 on the Arduino header: D13, D12, D11, and D10 for chip select |
| 1 jumper wire | From D11 (MOSI) to D12 (MISO), for the loopback test |

## Wiring

Connect **D11** to **D12** on the Arduino header CN5. Whatever the SPI sends then comes straight back to it.

---

## Four Wires

| Signal | Name | Direction |
|--------|------|-----------|
| **SCK** | Serial clock | Controller → target. The controller sets the pace |
| **MOSI** | Main out, sub in | Controller → target |
| **MISO** | Main in, sub out | Target → controller |
| **CS** | Chip select, also called **NSS** or **SS** | Controller → target. **Low** means "you are selected" |

Datasheets use several names for the same signals: `SDI` / `SDO` (data in and out, seen from the chip), `COPI` / `CIPO`, or `SDA` / `SCL` on some cheap modules, even though they are not I2C.

On the Nucleo, SPI1 uses these pins (UM1724, Table 19):

| Signal | Pin | Arduino name | Alternate function |
|--------|-----|--------------|--------------------|
| SCK | PA5 | D13 | AF5 |
| MISO | PA6 | D12 | AF5 |
| MOSI | PA7 | D11 | AF5 |
| CS | PB6 | D10 | Normal output, driven by software |

> 💡 PA5 is also LD2. While SPI1 runs, the LED flickers with the clock. To keep both, use SPI2 or SPI3 on other pins.

### Several devices

SCK, MOSI, and MISO are shared. Every device gets its **own CS wire**:

```mermaid
flowchart LR
    MCU["STM32<br/>controller"] -- "SCK, MOSI" --> A["Sensor"]
    MCU -- "SCK, MOSI" --> B["Display"]
    A -- "MISO" --> MCU
    B -- "MISO" --> MCU
    MCU -- "CS1" --> A
    MCU -- "CS2" --> B
```

Only the selected device drives MISO. The others let go of it, so they don't fight over the wire. No addresses, no pull-ups: the signals are driven high and low by [push-pull outputs](../04-gpio-and-interrupts/gpio-output.md#push-pull-and-open-drain), which is one reason why SPI can be so fast.

---

## Every Transfer Is an Exchange

Inside both the controller and the target sits an 8-bit **shift register**. MOSI and MISO join them into a ring:

```text
          controller                         target
      ┌─────────────────┐  MOSI      ┌─────────────────┐
      │ 7 6 5 4 3 2 1 0 ├───────────►│ 7 6 5 4 3 2 1 0 │
      └────────▲────────┘            └────────┬────────┘
               │            MISO              │
               └──────────────────────────────┘
```

On every clock pulse, each side pushes one bit out and takes one bit in. After 8 pulses, the two bytes have **swapped places**. That is why SPI is always full duplex:

- To **send**, you write a byte, and a byte arrives anyway. If you don't need it, read and ignore it.
- To **receive**, you must send something to make the clock run. Usually it is a **dummy byte** such as `0x00` or `0xFF`.

A typical register read from an SPI sensor:

```text
CS    ‾‾‾\______________________________/‾‾‾‾
MOSI      [ register | read flag ] [ dummy ]
MISO      [ ignored              ] [ value ]
```

Many sensors use bit 7 of the first byte as the read flag. The datasheet tells you the exact format.

---

## Clock Polarity and Phase

Two settings decide exactly when the bits change and when they are read:

- **CPOL** (polarity): the level of SCK when idle. 0 = low, 1 = high.
- **CPHA** (phase): which clock edge samples the data. 0 = the first edge, 1 = the second.

Together, they give four **modes**:

| Mode | CPOL | CPHA | Idle clock | Data is read on |
|------|------|------|------------|-----------------|
| 0 | 0 | 0 | Low | Rising edge |
| 1 | 0 | 1 | Low | Falling edge |
| 2 | 1 | 0 | High | Falling edge |
| 3 | 1 | 1 | High | Rising edge |

Mode 0:

```text
CS    ‾‾\________________________________________/‾‾
SCK   ____/‾\_/‾\_/‾\_/‾\_/‾\_/‾\_/‾\_/‾\________
MOSI  ===X b7 X b6 X b5 X b4 X b3 X b2 X b1 X b0 X===
           ↑    ↑    ↑   ...                read on every rising edge
```

The target's datasheet says which mode it needs, often in a timing diagram. **Mode 0** is the most common. If a device returns garbage that looks almost right, the mode is the first thing to check.

The bit order is a setting too. Most devices send the **most significant bit first**, the default of the STM32.

---

## Setting Up SPI1 with Registers

```c
RCC_APB2ENR |= (1U << 12);                 /* SPI1EN: SPI1 is on APB2 */

SPI1_CR1 = (1U << 9)                       /* SSM: chip select handled by software */
         | (1U << 8)                       /* SSI: the SPI's internal NSS stays high */
         | (3U << 3)                       /* BR = 011: 16 MHz / 16 = 1 MHz */
         | (1U << 2);                      /* MSTR: controller */
                                           /* CPOL = 0, CPHA = 0: mode 0 */
SPI1_CR1 |= (1U << 6);                     /* SPE: SPI on */
```

| Register | Field | Meaning | RM0390 |
|----------|-------|---------|--------|
| `SPI_CR1` | bit 0 `CPHA`, bit 1 `CPOL` | Clock mode | 26.7.1 |
| `SPI_CR1` | bit 2 `MSTR` | 1 = controller | 26.7.1 |
| `SPI_CR1` | bits 5:3 `BR` | Clock = bus clock / 2, 4, 8, … 256 | 26.7.1 |
| `SPI_CR1` | bit 6 `SPE` | SPI on | 26.7.1 |
| `SPI_CR1` | bit 7 `LSBFIRST` | 1 = least significant bit first | 26.7.1 |
| `SPI_CR1` | bits 9, 8 `SSM`, `SSI` | Software chip select, and the level of the internal NSS signal | 26.7.1 |
| `SPI_SR` | bit 0 `RXNE` | A byte has arrived | 26.7.3 |
| `SPI_SR` | bit 1 `TXE` | Ready for the next byte to send | 26.7.3 |
| `SPI_SR` | bit 7 `BSY` | A transfer is still running | 26.7.3 |
| `SPI_DR` | bits 15:0 | Write: send. Read: received | 26.7.4 |

> ⚠️ `SSI` matters. With software chip select, the SPI watches its internal NSS signal. If it goes low in controller mode, the SPI thinks another controller has taken over: it sets the **mode fault** flag `MODF`, switches itself off, and becomes a target (RM0390, section 26.3.13). Setting `SSI` keeps that signal high.

SPI1 can run at up to 45 Mbit/s (DS10693, section 3.24), much faster than the 1 MHz here. Start slowly, and raise the speed once everything works: long jumper wires don't like fast edges.

### One transfer

```c
static uint8_t spi_transfer(uint8_t out)
{
    while ((SPI1_SR & (1U << 1)) == 0U) { }    /* TXE */
    SPI1_DR = out;

    while ((SPI1_SR & (1U << 0)) == 0U) { }    /* RXNE: 8 clocks later */
    return (uint8_t)SPI1_DR;
}
```

The CS pin is a normal GPIO output: low before the first byte, high after the last. Before raising it, wait until `BSY` is 0. `TXE` only says that the last byte has moved into the shift register, not that it has left.

```c
GPIOB_BSRR = (1U << (6U + 16U));           /* CS low: select */
uint8_t value = spi_transfer(0x80U | 0x0FU);   /* hypothetical: read register 0x0F */
value = spi_transfer(0x00U);               /* dummy byte, the value comes back */
while ((SPI1_SR & (1U << 7)) != 0U) { }    /* BSY */
GPIOB_BSRR = (1U << 6);                    /* CS high: release */
```

The [SPI loopback example](../examples/07-spi-loopback/README.md) sends four bytes once per second. With the jumper wire from MOSI to MISO, they come back unchanged. Without it, MISO reads `0xFF`, because the program enables its pull-up resistor.

---

## The Same with CubeMX and the HAL

1. In *Connectivity → SPI1*, choose **Full-Duplex Master**. CubeMX selects PA5, PA6, and PA7.
2. In *Parameter Settings*, set *Prescaler* to **16**. *CPOL Low* and *CPHA 1 Edge* are mode 0. Leave *Hardware NSS Signal* disabled.
3. Click **PB6** and choose **GPIO_Output** for CS. In *System Core → GPIO*, set its *output level* to **High**, so that the device isn't selected at startup.
4. Generate the code.

```c
uint8_t tx[2] = { 0x80U | 0x0FU, 0x00U };    /* register and dummy byte */
uint8_t rx[2];

HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_RESET);   /* CS low */
HAL_SPI_TransmitReceive(&hspi1, tx, rx, 2, 100);        /* 2 bytes, timeout 100 ms */
HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_SET);     /* CS high */

/* rx[1] holds the register value */
```

`HAL_SPI_TransmitReceive` waits until the transfer has finished, so CS can go high right after it.

---

## SPI and I2C Compared

| | I2C | SPI |
|---|---|---|
| Wires | 2 (SDA, SCL), for any number of devices | 3 shared + 1 CS per device |
| Choosing a device | Address in every transfer | CS wire |
| Speed | 100 or 400 kHz, usually | Several MHz to tens of MHz |
| Direction | One way at a time | Both ways at once |
| Pull-ups | Required | Not needed |
| Confirmation | ACK after every byte | None: the controller can't tell whether anyone is listening |
| Distance | Short, inside one device | Short, inside one device |
| Typical devices | Sensors, small displays, clock and memory chips | Displays, SD cards, flash memory, fast ADCs, radio modules |

Choose I2C when you have many slow devices and few free pins. Choose SPI when you need speed, or when a device only offers SPI.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| Every byte reads `0xFF` or `0x00` | MISO isn't connected, CS isn't low, or the device has no power |
| The values are almost right but shifted by one bit | Wrong clock mode (CPOL / CPHA) |
| The SPI stops after the first byte, and `MSTR` is 0 again | Software chip select without `SSI`: a mode fault |
| The last byte gets cut off | CS went high before `BSY` was 0 |
| A second device answers at the same time | Two CS lines are low at once |
| Works at 1 MHz, fails at 8 MHz | Long wires, or the device can't go that fast |

---

## Try It Yourself

1. Run the [SPI loopback example](../examples/07-spi-loopback/README.md) and pull out the jumper wire while it runs. Then change the MISO pull-up to a pull-down. What does it read now?
2. Change the clock to 4 MHz (`BR = 001`) and to 125 kHz (`BR = 111`). Does the loopback still work?
3. Send 32 bytes instead of 4 and measure the time with SysTick or a timer. How close does it get to the theoretical time at 1 MHz?
4. Set `LSBFIRST` and send `0x01`. In loopback, the byte comes back unchanged. Why can't you see the difference this way?
5. Find an SPI device in your parts box, look up its mode and maximum clock in the datasheet, and read its identification register.

---

⬅️ [Previous: I2C](i2c.md) | [⬆️ Communication Protocols](README.md) | [Next: CAN Bus](can.md) ➡️
