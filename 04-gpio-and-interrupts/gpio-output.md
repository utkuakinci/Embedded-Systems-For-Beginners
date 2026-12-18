# GPIO Output

**GPIO** (general-purpose input/output) pins are the simplest way for a microcontroller to affect the world: your program sets a pin high or low, and the voltage on the pin follows. In [Your First LED](../03-toolchain-and-setup/first-led.md) you used one output with its default settings. This lesson looks at all the settings of an output pin, connects an LED on the breadboard, and shows how much a pin can safely drive.

## Topics Covered

- Pin modes
- Push-pull and open-drain
- Output speed and pull resistors
- Driving an external LED
- Current limits and 3.3 V levels

## In Simple Terms

An output pin is a **light switch that your program flips**. **Push-pull** actively pushes the line up and pulls it down. **Open-drain** can only pull it down and relies on a spring (a pull-up resistor) to bring it back up.

**Example:** your code flips the switch twice per second, and the LED on the breadboard blinks.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | |
| Breadboard and 2 jumper wires | |
| LED (any color) | |
| 330 Ω resistor | Limits the current to about 4 mA ([Resistors & LEDs](../01-electronics-basics/resistors-and-leds.md)) |

## Wiring

| Nucleo pin | Connect to |
|------------|------------|
| **PA6** (Arduino header **D12**, CN5) | One end of the 330 Ω resistor |
| Other end of the resistor | LED anode (the longer leg) |
| LED cathode (the shorter leg) | **GND** (CN6) |

> ⚠️ Never connect an LED to a pin without a resistor. Without it, the current is limited only by the pin itself, far above its safe limit.

---

## Pin Modes

Every pin has a two-bit field in `GPIOx_MODER` (RM0390, section 7.4.1) that selects one of four modes:

| `MODER` bits | Mode | Used for |
|--------------|------|----------|
| `00` | Input | Reading buttons and digital signals ([GPIO Input](gpio-input.md)) |
| `01` | General-purpose output | Your program sets the level: this lesson |
| `10` | Alternate function | A peripheral controls the pin, such as UART, SPI, or a PWM timer |
| `11` | Analog | ADC and DAC. Also the mode with the lowest power consumption |

After reset, most pins are inputs. The exceptions are the debug pins PA13, PA14, PA15, PB3, and PB4, which start in alternate function mode. That is why the reset value of `GPIOA_MODER` is `0xA800 0000` and not 0.

An output pin has three more settings, each in its own register:

| Register | Offset | Bits per pin | Selects |
|----------|--------|--------------|---------|
| `OTYPER` | `0x04` | 1 | Output type: push-pull or open-drain |
| `OSPEEDR` | `0x08` | 2 | Output speed |
| `PUPDR` | `0x0C` | 2 | Internal pull-up or pull-down resistor |

---

## Push-Pull and Open-Drain

Inside, each output has two transistors: one that connects the pin to 3.3 V, and one that connects it to GND.

```text
        Push-pull                          Open-drain

          3.3 V                           3.3 V
            │                               │
         ┌──┴──┐                           ┌┴┐ pull-up
  "1" ──►│ top │ on                        │ │ (external or internal)
         └──┬──┘                           └┬┘
            ├────────► pin                  ├────────► pin
         ┌──┴──┐                         ┌──┴──┐
  "0" ──►│ bot │ on                "0" ─►│ bot │ on
         └──┬──┘                         └──┬──┘
            │                               │
           GND                             GND
```

| Output type | Writing 1 | Writing 0 | Typical use |
|-------------|-----------|-----------|-------------|
| **Push-pull** (`OTYPER` = 0, the default) | Top transistor on: the pin is driven to 3.3 V | Bottom transistor on: the pin is driven to GND | LEDs, almost everything |
| **Open-drain** (`OTYPER` = 1) | Both off: the pin floats, and a **pull-up** resistor pulls it high | Bottom transistor on: the pin is driven to GND | Shared lines such as I2C, and talking to 5 V inputs |

Open-drain has two advantages:

- **Several outputs can share one wire.** If any of them pulls low, the line is low, and nothing is damaged. With push-pull, one output driving high and another driving low would make a short circuit between 3.3 V and GND. This is why [I2C](../07-communication/i2c.md) uses open-drain.
- **The high level comes from the pull-up, not from the chip.** With a pull-up to 5 V, an open-drain output can produce a 5 V signal, but **only on a pin marked FT** (five-volt tolerant) in the datasheet. PA6 is FT. PA5 is not ([Reading Datasheets](../01-electronics-basics/reading-datasheets.md)).

---

## Output Speed and Pull Resistors

**`OSPEEDR`** doesn't change how fast your program can toggle the pin. It sets how fast each edge rises and falls:

| `OSPEEDR` | Speed |
|-----------|-------|
| `00` | Low (the default for most pins) |
| `01` | Medium |
| `10` | Fast |
| `11` | High |

Faster edges are needed for fast signals such as SPI at many MHz. For an LED, a button, or anything that changes slowly, choose **low**: slow edges cause less electrical noise and less ringing on long wires.

**`PUPDR`** switches on an internal resistor of about 40 kΩ to 3.3 V or to GND ([Pull-Up & Pull-Down Resistors](../01-electronics-basics/pull-up-and-pull-down.md)). For a push-pull output it isn't needed: the transistors already drive the pin both ways. You will use it for inputs, and occasionally as the pull-up of an open-drain output when a weak one is enough.

---

## Driving the External LED

### With CubeMX and the HAL

In CubeMX, click **PA6** in the *Pinout* view and choose **GPIO_Output**. Then, in *System Core → GPIO*, select PA6 and set:

| Setting | Value |
|---------|-------|
| GPIO output level | Low |
| GPIO mode | Output Push Pull |
| GPIO Pull-up/Pull-down | No pull-up and no pull-down |
| Maximum output speed | Low |
| User Label | `EXT_LED` |

After generating the code, `MX_GPIO_Init()` contains the matching HAL call, and `main.h` defines `EXT_LED_Pin` and `EXT_LED_GPIO_Port`. In the main loop:

```c
    /* USER CODE BEGIN 3 */
    HAL_GPIO_WritePin(EXT_LED_GPIO_Port, EXT_LED_Pin, GPIO_PIN_SET);     /* on */
    HAL_Delay(500);
    HAL_GPIO_WritePin(EXT_LED_GPIO_Port, EXT_LED_Pin, GPIO_PIN_RESET);   /* off */
    HAL_Delay(500);
  }
  /* USER CODE END 3 */
```

### With registers

The [GPIO output example](../examples/04-gpio-output/README.md) sets up both PA5 and PA6 with one function, so you can see each setting:

```c
/* Make one pin of port A a push-pull output, low speed, no pull resistor */
static void gpioa_make_output(uint32_t pin)
{
    GPIOA_MODER   &= ~(3U << (pin * 2U));
    GPIOA_MODER   |=  (1U << (pin * 2U));   /* 01: general-purpose output */
    GPIOA_OTYPER  &= ~(1U << pin);          /* 0: push-pull */
    GPIOA_OSPEEDR &= ~(3U << (pin * 2U));   /* 00: low speed is enough for an LED */
    GPIOA_PUPDR   &= ~(3U << (pin * 2U));   /* 00: no pull-up, no pull-down */
}
```

Then it blinks the two LEDs in turn. One write to `BSRR` sets one pin and clears the other at the same moment ([Registers](../02-microcontroller-basics/registers.md#setting-a-pin-in-one-step-bsrr)):

```c
GPIOA_BSRR = (1U << EXT_LED_PIN) | (1U << (LD2_PIN + 16U));   /* PA6 high, PA5 low */
delay(500000U);
GPIOA_BSRR = (1U << LD2_PIN) | (1U << (EXT_LED_PIN + 16U));   /* PA5 high, PA6 low */
delay(500000U);
```

### Source or sink

The LED above lights when the pin is **high**: the pin **sources** current. You can also connect it the other way round: from 3.3 V through the resistor and the LED into the pin. Then it lights when the pin is **low**, and the pin **sinks** the current.

| Connection | LED on when | Called |
|------------|-------------|--------|
| Pin → resistor → LED → GND | Pin high | Active-high |
| 3.3 V → resistor → LED → pin | Pin low | Active-low |

Both work equally well on the STM32. Active-low is common on boards, so a "1" that turns something **off** is not a bug. Check the schematic.

---

## Current Limits and 3.3 V Levels

A pin is not a power supply. The datasheet (DS10693) gives these limits:

| Limit | Value | Source |
|-------|-------|--------|
| Normal current per pin, output level guaranteed within 0.4 V | ±8 mA | Table 57 |
| Relaxed current per pin, output level within 1.3 V | ±20 mA | Table 57 |
| **Absolute maximum** per pin | ±25 mA | Table 14 |
| **Absolute maximum** for all pins together | 120 mA | Table 14 |

The LED in this lesson takes about (3.3 V − 2.0 V) / 330 Ω ≈ 4 mA: well inside the normal range. Ten LEDs at 4 mA are fine too. A motor, a relay, or a strip of LEDs is not: use a transistor or a driver chip, which you will meet in [Motors](../08-sensors-and-actuators/motors.md).

The output levels follow from the supply of 3.3 V:

| | Value at up to 8 mA |
|---|---------------------|
| High (`VOH`) | at least 3.3 V − 0.4 V = 2.9 V |
| Low (`VOL`) | at most 0.4 V |

A 3.3 V high is enough for most modern chips. Some 5 V chips need at least 3.5 V (0.7 × 5 V) to see a high. For those, use an open-drain output with a pull-up to 5 V on an FT pin, or a **level shifter**.

> ⚠️ The current flows through the chip. Even within the limits, many pins driving heavy loads at the same time warm the chip and disturb the supply. Keep loads small, and use the low speed setting.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The LED doesn't light at all | LED reversed (the longer leg goes towards the pin), wrong pin on the header, the GPIOA clock isn't enabled, or the pin is still an input |
| The LED is very dim | The pin is open-drain, and only the weak internal pull-up (about 40 kΩ) supplies the current. Or the resistor is much larger than planned |
| The LED lights when it should be off | It is wired active-low. Swap the logic, or the wiring |
| Writing `ODR` has no effect on an open-drain pin | Open-drain can't drive high. Add a pull-up resistor |
| The chip gets warm, or resets randomly | Too much current through the pins. Check every load against the limits |
| Configuring port A broke debugging | PA13 or PA14 were changed by writing the whole `MODER` register with `=` |

---

## Try It Yourself

1. Change the output example so that PA6 blinks twice as fast as PA5.
2. Rewire the LED active-low (3.3 V → resistor → LED → PA6). Which line of the program do you need to change to keep the same behavior?
3. Set PA6 to open-drain (`OTYPER` bit 6 = 1) without any pull-up. What does the LED do with the active-high wiring? With the active-low wiring? Explain both.
4. Calculate the current with a 1 kΩ resistor instead of 330 Ω. Does the LED still light visibly?
5. You want to switch eight LEDs at 15 mA each. Is that within the limits? What would you change?

---

[⬆️ GPIO & Interrupts](README.md) | [Next: GPIO Input](gpio-input.md) ➡️
