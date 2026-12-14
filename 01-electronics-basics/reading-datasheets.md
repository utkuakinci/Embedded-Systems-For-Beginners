# Reading Datasheets

Tutorials tell you what worked for someone else. Datasheets tell you what is true for your part. They look intimidating, but you only need a few pages at a time. This lesson shows you which document to open, where to look, and how to read the tables and diagrams.

## Topics Covered

- Datasheet, reference manual, and user manual: which one to open
- Absolute maximum ratings and operating conditions
- Pinouts and alternate functions
- Reading timing diagrams

## In Simple Terms

A datasheet is an **encyclopedia, not a novel**. Nobody reads it from cover to cover: you look up the entry you need. The **absolute maximum ratings** are the weight limit sign on a bridge: not a target for normal use, but the point beyond which damage may begin.

**Example:** to learn which pin drives the green LED, open the Nucleo board's user manual. To learn how to switch that pin, open the chip's reference manual.

---

## Which Document Do I Need?

For a small sensor, one datasheet contains everything. For a microcontroller, the information is split across several documents:

| Document | Number | Answers questions like |
|----------|--------|------------------------|
| **Datasheet** | DS10693 | How much current can a pin deliver? What can pin PA5 do? |
| **Reference manual** | RM0390 | Which register sets a pin to output? How does the timer work? |
| **Board user manual** | UM1724 | Where is the LED connected? Which pin is D13? |
| **Programming manual** | PM0214 | How do the Cortex-M4 core and its interrupts work? |
| **Errata sheet** | – | Does the chip have known faults? |

A simple way to remember it:

- **Electrical limits and pins** → datasheet
- **Registers and behavior** → reference manual
- **The board around the chip** → user manual

All of them are free. Search for the number on [st.com](https://www.st.com).

> 💡 Documents are revised from time to time, and table numbers can change. The numbers in this lesson refer to **DS10693 Rev 11** and **UM1724 Rev 17**. If yours is newer, search for the table's title instead.

---

## How to Search Instead of Read

1. **Check the part number** on the first page. STM32F446**RE** means 64 pins and 512 KB of flash. Other letters mean other versions.
2. **Use the table of contents** in the PDF viewer's side panel.
3. **Search for the exact name** (`Ctrl` + `F`): `PA5`, `MODER`, `Output current`.
4. **Read the conditions and footnotes.** A value often applies only at a certain voltage or temperature.

---

## Absolute Maximum Ratings and Operating Conditions

These two tables look similar, but they mean very different things:

| | Absolute maximum ratings | Operating conditions |
|---|--------------------------|----------------------|
| Meaning | Beyond this, the chip may be damaged | Within this range, the chip works as described |
| Use it to | Know the danger zone | Design your circuit |
| Supply voltage (V<sub>DD</sub>) of the STM32F446 | −0.3 to 4.0 V | 1.7 to 3.6 V |

At 3.8 V, the chip isn't destroyed immediately, but nothing in the datasheet promises that it works correctly. Design for the operating conditions, and stay well away from the absolute maximum.

### Min, typ, max

Most tables have three columns:

| Column | Meaning |
|--------|---------|
| **Min** / **Max** | The manufacturer's limits for this value |
| **Typ** | A typical chip at normal conditions. It is **not** guaranteed |

**Example:** the internal pull-up resistor is listed with min 30 kΩ, typ 40 kΩ, and max 50 kΩ (Table 56). Your circuit must work with every value from 30 to 50 kΩ, not just with 40.

---

## Case Study: Can I Connect 5 V to This Pin?

You have a sensor with a 5 V output, and the STM32 runs at 3.3 V. Is that safe? The answer depends on the pin, and the datasheet settles it in two steps.

**Step 1: find the pin.** The pin description table (Table 10) has a column called **I/O structure**:

| Pin | I/O structure |
|-----|---------------|
| PA4 | `TTa` |
| PA5 | `TTa` |
| PA6 | `FT` |

**Step 2: look up the abbreviation** in the legend before the table:

| Abbreviation | Meaning |
|--------------|---------|
| `FT` | 5 V tolerant I/O |
| `TTa` | 3.3 V tolerant I/O, directly connected to the ADC |

So a 5 V signal is acceptable on PA6, but **it can damage PA4 and PA5**, even though the pins are right next to each other.

Now read the footnotes. They add that an FT pin only tolerates a voltage above V<sub>DD</sub> if its internal pull-up and pull-down resistors are **switched off**.

> ⚠️ If you are not sure, treat every pin as a 3.3 V pin.

---

## Pinouts and Alternate Functions

Most pins can do several jobs. Besides being a normal input or output, a pin can be connected to a timer, a UART, or another peripheral. These jobs are called **alternate functions**, numbered AF0 to AF15.

Table 11 of the datasheet lists them. A part of the row for PA5:

| Pin | AF1 | AF5 |
|-----|-----|-----|
| PA5 | `TIM2_CH1` | `SPI1_SCK` |

This tells you that PA5 can produce a PWM signal with timer 2, or serve as the clock of SPI1. It can't do both at the same time.

### One pin, several names

The same pin has a different name in each document:

| Name | Where it is used |
|------|------------------|
| PA5 | Datasheet, reference manual, and your code |
| D13 | Printed on the board next to the Arduino connector |
| Pin 21 | The physical leg of the 64-pin chip |
| LD2 | The green LED connected to it |

UM1724 translates between them: Table 19 lists the Arduino connectors of the Nucleo-F446RE, and section 7.6 describes the LEDs.

> 💡 Because the LED is connected to PA5, using PA5 for SPI makes the LED flicker. That isn't a fault.

---

## Reading Timing Diagrams

Timing diagrams show how signals change over time, from left to right. Here is a simplified one for a made-up SPI sensor:

```text
          ______                                       ______
CS              |_____________________________________|
                :       ____      ____      ____      :
SCK   __________:______|    |____|    |____|    |_____:_______
                :      :                        :     :
                |<---->|                        |<--->|
                  t_su                            t_h
```

| Symbol | Name | Min | Max | Unit |
|--------|------|-----|-----|------|
| t_su | CS setup time before the first clock edge | 50 | – | ns |
| t_h | CS hold time after the last clock edge | 20 | – | ns |
| f_SCK | Clock frequency | – | 10 | MHz |

How to read it:

- **Setup time:** after you pull CS low, wait **at least** 50 ns before the first clock edge.
- **Hold time:** after the last clock edge, keep CS low for **at least** 20 ns.
- **Clock frequency:** you may go slower than 10 MHz, but not faster.

Is 50 ns a lot? At 180 MHz, one clock cycle of the STM32F446RE takes about 5.6 ns, so 50 ns is about 9 cycles. The processor can be too fast for the sensor. That is why code that works in slow debug builds sometimes fails when it is optimized.

### Symbols in timing diagrams

| You see | It means |
|---------|----------|
| A line at the top or bottom | The signal is high or low |
| Two parallel lines | Data is stable; it may be 0 or 1 |
| Crossing lines (X) | Data changes here. Don't read it now |
| A line in the middle | Nobody drives the signal (high impedance) |

---

## A Checklist for Any New Part

Answer these questions before you connect a new sensor or module:

1. Which **supply voltage** does it need?
2. Which **voltage** do its signals have? Is that safe for my STM32 pin?
3. How much **current** does it need?
4. Which **interface** does it use (I2C, SPI, UART, analog), and what is its address or maximum speed?
5. Which **extra parts** are required, such as pull-up resistors or capacitors? Look for "typical application circuit".

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| You can't find a register in the datasheet | Registers are described in the reference manual |
| A value doesn't match your chip | You opened the datasheet of a similar part. Compare the full part number |
| The circuit works on your desk but fails in the cold | It was designed with typical values instead of min and max |
| A pin stopped working after connecting a 5 V module | The pin wasn't 5 V tolerant |
| A chip answers only sometimes | A setup or hold time isn't respected |

---

## Try It Yourself

Download DS10693 and UM1724 and use them to answer these questions.

1. Which STM32 pin is connected to the Arduino pin D2 on the Nucleo-F446RE?
2. Is PA10 5 V tolerant?
3. What is the highest voltage allowed on the BOOT0 pin according to the absolute maximum ratings?
4. Which alternate function number connects PA2 to `USART2_TX`?
5. Choose a sensor you own or would like to buy, and go through the checklist above.

---

⬅️ [Previous: Breadboards & Wiring](breadboards.md) | [⬆️ Electronics Basics](README.md)
