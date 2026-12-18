# GPIO Input

An input pin lets your program find out whether a voltage is high or low: a button, a switch, a sensor with a digital output, or a signal from another chip. This lesson shows how the STM32 decides between high and low, why an unconnected input gives random values, and how to read the user button with a loop.

## Topics Covered

- Input mode and the input data register
- High, low, and the gap in between
- Using the internal pull resistors
- Reading the user button (PC13)
- Polling

## In Simple Terms

An input pin is a **window your program looks through**. It shows only one of two pictures: high or low. **Polling** means walking to the window again and again, and you only see what is there at the moment you look.

**Example:** the loop looks at the button, sees "pressed", and turns on the LED. If the loop is busy elsewhere during a quick press, it misses it.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | The user button **B1** (blue) is on the board |
| Push button and 2 jumper wires | Optional, for the external button |

## Wiring

Only for the optional external button:

| Nucleo pin | Connect to |
|------------|------------|
| **PA10** (Arduino header **D2**, CN9) | One leg of the button |
| **GND** | The other leg of the button |

No resistor is needed: the pin's internal pull-up keeps it high while the button is open.

---

## Input Mode and IDR

A pin is an input when its `MODER` field is `00`, which is the reset value for most pins. Its current level is then bit *n* of the **input data register**, `GPIOx_IDR` (offset `0x10`, RM0390 section 7.4.5):

```c
#define GPIOC_IDR  (*(volatile uint32_t *)0x40020810U)   /* GPIOC base 0x40020800 + 0x10 */

uint32_t level = (GPIOC_IDR >> 13) & 1U;   /* level of PC13: 0 or 1 */
```

`IDR` is read-only (`r`): writing it does nothing. The hardware samples all 16 pins of the port on every clock cycle of the AHB1 bus (RM0390, section 7.3), so a read always returns the current levels. `volatile` makes sure that every read in your code really reads the register ([C Basics](../00-prerequisites/c-basics.md#volatile-look-every-time)).

> 💡 The port's clock must be on even for inputs. Without it, `IDR` isn't updated.

---

## High, Low, and the Gap in Between

The input decides between 0 and 1 by comparing the voltage with two thresholds (DS10693, Table 56, at VDD = 3.3 V):

| Voltage on the pin | Read as |
|--------------------|---------|
| Below 0.3 × 3.3 V ≈ **1.0 V** | Guaranteed **0** |
| Between 1.0 V and 2.3 V | Not guaranteed: could be either |
| Above 0.7 × 3.3 V ≈ **2.3 V** | Guaranteed **1** |

The input is a **Schmitt trigger**: its switching point going up is higher than going down, by about 10 % of VDD (the **hysteresis**). A slowly changing or slightly noisy signal therefore switches once, instead of flickering between 0 and 1 around a single threshold.

> ⚠️ Pins marked FT accept up to VDD + 4.0 V, so 5 V is fine while the chip is powered. Without power, the limit drops to about 4 V. Pins marked TTa, such as PA4 and PA5, must never see more than 4.0 V (DS10693, Table 13, and [Reading Datasheets](../01-electronics-basics/reading-datasheets.md)). PA10 is FT.

---

## Floating Inputs and Pull Resistors

A button only makes a connection while it is pressed. When it is open, the pin is connected to nothing: it is **floating**. A floating input picks up noise from nearby wires and your finger, and reads random values ([Pull-Up & Pull-Down Resistors](../01-electronics-basics/pull-up-and-pull-down.md)).

A **pull resistor** gives the pin a defined level while nothing else drives it. The STM32 has one of each inside every pin, about 40 kΩ (30 to 50 kΩ, DS10693 Table 56), selected with `GPIOx_PUPDR`:

| `PUPDR` bits | Internal resistor | Button connected to | Reads when released | Reads when pressed |
|--------------|-------------------|---------------------|---------------------|--------------------|
| `00` | None | (needs an external resistor) | | |
| `01` | **Pull-up** to 3.3 V | GND | 1 | 0 (active-low) |
| `10` | **Pull-down** to GND | 3.3 V | 0 | 1 (active-high) |

The pull-up with a button to GND is the most common choice. It needs no extra parts, and the button never connects anything to the supply.

For the external button on PA10:

```c
GPIOA_MODER &= ~(3U << (10U * 2U));   /* PA10: input */
GPIOA_PUPDR &= ~(3U << (10U * 2U));
GPIOA_PUPDR |=  (1U << (10U * 2U));   /* 01: pull-up */
```

> 💡 40 kΩ is a **weak** pull. It is fine for a button next to the board. Long wires or noisy surroundings need a stronger external resistor, such as 4.7 kΩ or 10 kΩ.

---

## Reading the User Button B1

The blue button **B1** is connected to **PC13** (UM1724, section 7.7). Pressing it connects PC13 to GND, and the board already has a pull-up resistor on this line. So:

| B1 | PC13 reads |
|----|------------|
| Released | 1 |
| Pressed | **0** |

Because the board provides the pull-up, the internal one isn't needed for PC13.

### With CubeMX and the HAL

A project created with the board selector already configures PC13 as an input with the label `B1`. Read it with `HAL_GPIO_ReadPin()`:

```c
    /* USER CODE BEGIN 3 */
    if (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_RESET)   /* pressed */
    {
        HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_SET);
    }
    else
    {
        HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);
    }
  }
  /* USER CODE END 3 */
```

> 💡 With the board selector's default settings, CubeMX sets up PC13 for an **interrupt** (`GPIO_EXTI13`) rather than as a plain input. Reading it with `HAL_GPIO_ReadPin()` still works. You will use the interrupt in [Interrupts](interrupts.md).

### With registers

The [button polling example](../examples/04-button-polling/README.md) does the same with registers:

```c
int main(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 2);     /* GPIOAEN and GPIOCEN */

    GPIOA_MODER &= ~(3U << (LD2_PIN * 2U));
    GPIOA_MODER |=  (1U << (LD2_PIN * 2U));   /* PA5: output */

    GPIOC_MODER &= ~(3U << (B1_PIN * 2U));    /* PC13: 00 = input (also the reset value) */
    GPIOC_PUPDR &= ~(3U << (B1_PIN * 2U));    /* no internal pull: the board has one */

    while (1)
    {
        if ((GPIOC_IDR & (1U << B1_PIN)) == 0U)   /* 0 = pressed */
        {
            GPIOA_BSRR = (1U << LD2_PIN);              /* LED on */
        }
        else
        {
            GPIOA_BSRR = (1U << (LD2_PIN + 16U));      /* LED off */
        }
    }
}
```

Note the two clocks: port A for the LED, and port C for the button.

---

## Polling

The loop above is **polling**: it checks the input again and again. It is simple and reliable, as long as the loop comes back to the input often enough.

```mermaid
flowchart LR
    A["Read the button"] --> B["Update the LED"]
    B --> C["Other work"]
    C --> A
```

The trouble starts when the loop does other work. If "other work" takes 500 ms, for example `HAL_Delay(500)` for a blinking LED, a press shorter than that can happen entirely between two reads and is never seen.

### Detecting a press, not a level

Often you want to react **once per press**, not for as long as the button is held, for example to count presses or to switch between modes. Then compare the new reading with the previous one, and act on the change from 1 to 0 (an **edge**):

```c
static uint32_t previous = 1U;               /* released */
uint32_t now = (GPIOC_IDR >> 13) & 1U;

if ((previous == 1U) && (now == 0U))         /* falling edge: just pressed */
{
    presses++;
}
previous = now;
```

Try this with a counter, and you will find that one press sometimes counts as two or more. The reason is the subject of the next lesson: [Debouncing](debouncing.md).

| Polling is good when ... | Use an interrupt when ... |
|--------------------------|---------------------------|
| The loop is short and runs often | The loop is long, or waits a lot |
| Events last longer than one loop | Events are short, and none may be missed |
| Simplicity matters most | The CPU should sleep until something happens |

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The input reads random values, or changes when you touch the wires | Floating input. Switch on a pull resistor |
| The button always reads the same value | The port's clock isn't on, or the pull resistor pulls the same way as the button connects |
| The logic is inverted | The button is active-low: pressed reads **0** |
| A short press is missed | The loop takes too long between two reads |
| One press counts several times | Contact bounce. See [Debouncing](debouncing.md) |
| The pin was damaged by a 5 V signal | It wasn't an FT pin, or the chip wasn't powered at the time |

---

## Try It Yourself

1. Run the polling example. Then add a `delay()` of about one second inside the loop. How short can a press be before it is missed?
2. Wire the external button on PA10 with the internal pull-up. Make LD2 light while **either** button is pressed.
3. Switch off the pull-up on PA10 (`PUPDR` = `00`) and watch the reading in the debugger while you move your hand near the wire.
4. Write a program that toggles LD2 once per press of B1, using the edge detection above. Does it always work?
5. Which `PUPDR` value would you use for a button connected between a pin and 3.3 V? What does the pin read when the button is pressed?

---

⬅️ [Previous: GPIO Output](gpio-output.md) | [⬆️ GPIO & Interrupts](README.md) | [Next: Debouncing](debouncing.md) ➡️
