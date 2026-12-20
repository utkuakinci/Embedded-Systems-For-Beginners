# PWM

A digital pin knows only two levels: 0 V and 3.3 V. Yet you can dim an LED, set the speed of a motor, or move a servo to any angle with it. The trick is **PWM** (pulse-width modulation): switching the pin on and off quickly, and changing how long it stays on. A timer can do this in hardware, without any work for the CPU.

## Topics Covered

- Frequency and duty cycle
- How a timer channel generates PWM
- Alternate functions: connecting a pin to a timer
- Fading an LED
- Controlling a servo

## In Simple Terms

PWM is **flicking a light switch faster than the eye can follow**. If the light is on half of the time, you see a dimmer lamp, not a flickering one. The **duty cycle** is the share of time the switch is on, and the **frequency** is how often you flick it. The pin itself is still only ever fully on or fully off.

**Example:** raising the duty cycle step by step from 0 % to 100 % makes the LED fade in.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | The fade uses the on-board LED **LD2** (PA5) |
| Hobby servo (optional) | A small 5 V servo, for the last section |
| 5 V power supply (optional) | For the servo, see [Controlling a Servo](#controlling-a-servo) |

---

## Frequency and Duty Cycle

A PWM signal repeats the same pattern again and again: high for a while, then low for the rest of the period.

```text
            ┌──┐        ┌──┐        ┌──┐
  25 %      │  │        │  │        │  │
          ──┘  └────────┘  └────────┘  └──────

            ┌─────┐     ┌─────┐     ┌─────┐
  50 %      │     │     │     │     │     │
          ──┘     └─────┘     └─────┘     └───

            ┌────────┐  ┌────────┐  ┌────────┐
  75 %      │        │  │        │  │        │
          ──┘        └──┘        └──┘        └

            |← period →|
```

| Term | Meaning | Example |
|------|---------|---------|
| **Period** | Time for one high-low pattern | 1 ms |
| **Frequency** | Periods per second: 1 / period | 1 kHz |
| **Duty cycle** | Share of the period that the signal is high | 25 % = high for 0.25 ms of each 1 ms |

The frequency stays the same in all three signals above. Only the duty cycle changes.

### Why it works

Many things react too slowly to follow the pulses, and only feel the **average**:

- **The eye** can't see an LED switching 1000 times per second. It sees the average brightness.
- **A motor** has mass and inductance. It can't speed up and slow down 20 000 times per second, so it turns at a speed set by the average voltage.
- **An RC filter** smooths the pulses into a real voltage: about duty cycle × 3.3 V. You will build one in [Filtering](../06-analog/filtering.md).

A **servo** is different: it reads the pulse width itself as a command. You will see it at the end of this lesson.

---

## How a Timer Generates PWM

From [Timers](timers.md), you know that the counter `CNT` counts from 0 to `ARR` and starts again. A timer **channel** adds a fourth register, the compare register `CCR`, and compares the counter with it all the time. In **PWM mode 1**, the output is high while `CNT < CCR`, and low otherwise (RM0390, section 17.4.7):

```text
CNT  ARR ┤      /|      /|      /|
         │     / |     / |     / |
     CCR ┼ ─ ─/─ ┼ ─ ─/─ ┼ ─ ─/─ ┼ ─
         │   /   |   /   |   /   |
       0 ┼──/    |──/    |──/    |──

         ┌───┐   ┌───┐   ┌───┐
output   │   │   │   │   │   │
       ──┘   └───┘   └───┘   └───
         CNT<CCR
```

- **`ARR` sets the frequency**, as for any timer period.
- **`CCR` sets the duty cycle**: duty cycle = `CCR` / (`ARR` + 1).

```text
Goal: 1 kHz with a 16 MHz timer clock, duty cycle in steps of 0.1 %

1. Tick of 1 µs:         PSC = 16 - 1 = 15
2. Period of 1000 ticks: ARR = 1000 - 1 = 999    →  1 ms, 1 kHz
3. Duty cycle:           CCR = 0 ... 1000         →  CCR = 250 gives 25 %
```

`CCR = 0` gives a pin that stays low (0 %). `CCR = ARR + 1` or more gives a pin that stays high (100 %).

TIM2 has four channels, so it can generate four PWM signals with the same frequency and four different duty cycles, on `CCR1` to `CCR4`.

### Resolution and frequency

The number of possible duty cycle steps is `ARR + 1`. With a fixed timer clock, a higher frequency leaves fewer steps:

| PWM frequency | Ticks per period at 16 MHz (PSC = 0) | Steps |
|---------------|--------------------------------------|-------|
| 1 kHz | 16 000 | 16 000 |
| 20 kHz | 800 | 800 |
| 1 MHz | 16 | 16 |

### Which frequency?

| Load | Typical PWM frequency | Why |
|------|----------------------|-----|
| LED | A few hundred Hz to a few kHz | Below about 100 Hz, the flicker becomes visible, especially when you move your eyes |
| DC motor | Around 20 kHz | Lower frequencies can be heard as a whine from the motor |
| Hobby servo | 50 Hz | Set by the servo, see below |

---

## Connecting a Pin to a Timer

So far, a pin was either an input or a GPIO output, controlled by your code. For PWM, the **timer** must drive the pin. This is the fourth pin mode from [GPIO Output](../04-gpio-and-interrupts/gpio-output.md#pin-modes): **alternate function** (`MODER = 10`).

Each pin can be connected to a fixed list of peripherals. The list is Table 11, *Alternate function*, in the datasheet DS10693. For the LED pin:

| Pin | Arduino name | AF1 | AF2 |
|-----|--------------|-----|-----|
| PA5 | D13, LD2 | **TIM2_CH1** | — |
| PA6 | D12 | TIM1_BKIN | **TIM3_CH1** |

The number of the function goes into the alternate function registers: `GPIOx_AFRL` for pins 0 to 7, `GPIOx_AFRH` for pins 8 to 15, 4 bits per pin (RM0390, section 7.4.9).

```c
/* PA5: alternate function mode (10), AF1 = TIM2_CH1 */
GPIOA_MODER &= ~(3U << (5U * 2U));
GPIOA_MODER |=  (2U << (5U * 2U));
GPIOA_AFRL  &= ~(0xFU << (5U * 4U));
GPIOA_AFRL  |=  (1U   << (5U * 4U));
```

> 💡 You rarely need to open Table 11 yourself: when you click a pin in CubeMX, it lists every function that pin can have.

---

## Fading an LED

The [PWM fade example](../examples/05-pwm-fade/README.md) makes LD2 fade in and out with TIM2 channel 1 at 1 kHz.

### Setting it up with registers

```c
/* Time base: 1 MHz ticks, 1 kHz PWM */
TIM2_PSC = 16U - 1U;
TIM2_ARR = PWM_PERIOD - 1U;                /* PWM_PERIOD = 1000 */
TIM2_CCR1 = 0U;

/* Channel 1: PWM mode 1 (OC1M = 110), with preload (OC1PE) */
TIM2_CCMR1 &= ~((7U << 4) | (3U << 0));    /* clear OC1M and CC1S (00 = output) */
TIM2_CCMR1 |=  (6U << 4) | (1U << 3);      /* OC1M = 110, OC1PE */
TIM2_CCER  |=  (1U << 0);                  /* CC1E: connect the channel to the pin */

TIM2_CR1 = (1U << 7);                      /* ARPE */
TIM2_EGR = (1U << 0);                      /* UG: load PSC, ARR, and CCR1 now */
TIM2_SR  = 0U;
TIM2_CR1 |= (1U << 0);                     /* CEN */
```

| Register | Field | Meaning | RM0390 |
|----------|-------|---------|--------|
| `TIMx_CCMR1` | bits 1:0 `CC1S` | 00: channel 1 is an **output** | 17.4.7 |
| `TIMx_CCMR1` | bit 3 `OC1PE` | Preload: a new `CCR1` waits for the next update | 17.4.7 |
| `TIMx_CCMR1` | bits 6:4 `OC1M` | 110: PWM mode 1, high while `CNT < CCR1` | 17.4.7 |
| `TIMx_CCER` | bit 0 `CC1E` | Channel 1 output enabled | 17.4.9 |
| `TIMx_CCR1` | | Compare value of channel 1: the duty cycle | 17.4.13 |

Channel 2 has the same fields in the upper half of `CCMR1`. Channels 3 and 4 use `CCMR2`.

`OC1PE` does for `CCR1` what `ARPE` does for `ARR`. Without it, a new value written in the middle of a period could produce one pulse that is too short or too long. With it, every period is complete.

### Changing the duty cycle

The timer generates the PWM signal on its own. The main loop only changes `CCR1`, once every 2 periods:

```c
if ((TIM2_SR & (1U << 0)) != 0U)       /* UIF: one PWM period has passed */
{
    TIM2_SR = ~(1U << 0);              /* clear UIF (rc_w0) */

    if (++periods >= PERIODS_PER_STEP)
    {
        periods = 0U;
        duty = (uint32_t)((int32_t)duty + step);
        if ((duty == 0U) || (duty == PWM_PERIOD))
        {
            step = -step;              /* turn around at 0 % and 100 % */
        }
        TIM2_CCR1 = duty;
    }
}
```

1000 steps of 2 ms take 2 s from off to full brightness.

### The eye isn't linear

Watch the example closely: the LED gets brighter quickly at the start, and seems to change little in the upper half. The eye is much more sensitive to changes in dim light than in bright light, so 50 % duty cycle looks much brighter than "half".

A common correction is to square the value: with `x` running evenly from 0 to 1000, use `CCR1 = x * x / 1000`. The LED then seems to fade evenly. This is called **gamma correction**.

---

## The Same with CubeMX and the HAL

1. Click **PA5** in the *Pinout view* and choose **TIM2_CH1**. The pin is now a timer output, so `HAL_GPIO_WritePin()` no longer controls it.
2. In *Timers → TIM2*, set *Clock Source* to **Internal Clock** and *Channel1* to **PWM Generation CH1**.
3. In *Parameter Settings*, set *Prescaler* to **15**, *Counter Period* to **999**, and under *PWM Generation Channel 1*, *Pulse* (this is `CCR1`) to **0**. Check that *APB1 Timer clocks* is 16 MHz, as in [Timers](timers.md#the-same-with-cubemx-and-the-hal).
4. Generate the code.

Start the channel, then change the duty cycle whenever you like:

```c
  /* USER CODE BEGIN 2 */
  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
  /* USER CODE END 2 */

  while (1)
  {
    /* USER CODE BEGIN 3 */
    for (uint32_t duty = 0; duty <= 1000; duty += 5)
    {
      __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, duty);
      HAL_Delay(10);
    }
    for (uint32_t duty = 1000; duty > 0; duty -= 5)
    {
      __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, duty);
      HAL_Delay(10);
    }
  }
  /* USER CODE END 3 */
```

`__HAL_TIM_SET_COMPARE()` writes `CCR1`. The `HAL_Delay()` calls only set the speed of the fade. The PWM signal itself never depends on the CPU.

---

## Controlling a Servo

A hobby servo turns its arm to an angle and holds it there. It expects a pulse every 20 ms (50 Hz), and the **width** of the pulse sets the angle:

```text
           1 ms                 1.5 ms               2 ms
          ┌─┐                  ┌──┐                 ┌───┐
          │ │                  │  │                 │   │
        ──┘ └──── ... ───    ──┘  └─── ... ───    ──┘   └── ... ───
          one end              middle               other end
          |←──── 20 ms ────→|
```

1 ms to 2 ms is the common range. Many servos accept a wider range, such as 0.5 ms to 2.5 ms, for more travel: check the datasheet, and move toward the ends carefully, since a servo pushing against its own stop draws a lot of current and gets hot.

With a 1 µs tick, the numbers are easy to read:

| Setting | Value | Result |
|---------|-------|--------|
| `PSC` | 15 | 1 µs ticks at 16 MHz |
| `ARR` | 19 999 | 20 ms period, 50 Hz |
| `CCR` | 1000 to 2000 | Pulse width in µs |

### Wiring

Use **PA6** (D12), channel 1 of TIM3, so that LD2 stays free:

| Servo wire (common colors) | Connect to |
|----------------------------|------------|
| Brown or black: ground | GND of the supply **and** GND of the Nucleo |
| Red: power | +5 V of the supply |
| Orange, yellow, or white: signal | D12 (PA6) |

> ⚠️ A servo draws a large current in short bursts when it moves, and much more when it is blocked. Powered from the Nucleo's 5 V pin, this can pull the USB voltage down and reset the board. Use a separate 5 V supply, and connect its ground to the Nucleo's ground: without a common ground, the signal has no reference.

Most hobby servos accept a 3.3 V signal even when they are powered with 5 V. If yours doesn't react reliably, its datasheet tells you the input threshold.

### The code

In CubeMX, set PA6 to **TIM3_CH1**, *Channel1* of TIM3 to **PWM Generation CH1**, *Prescaler* to **15**, and *Counter Period* to **19999**. Then:

```c
  /* USER CODE BEGIN 2 */
  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
  /* USER CODE END 2 */

  while (1)
  {
    /* USER CODE BEGIN 3 */
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 1000);   /* one end */
    HAL_Delay(1000);
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 1500);   /* middle */
    HAL_Delay(1000);
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 2000);   /* other end */
    HAL_Delay(1000);
  }
  /* USER CODE END 3 */
```

> 💡 Motors need far more current than a pin can deliver (8 mA in normal use, see [GPIO Output](../04-gpio-and-interrupts/gpio-output.md#current-limits-and-33-v-levels)), so the PWM pin controls a transistor or a motor driver instead. That is covered in [Motors](../08-sensors-and-actuators/motors.md).

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The timer runs, but the pin stays low | The pin isn't in alternate function mode, or the wrong AF number is set |
| The pin stays low, the AF is right | `CC1E` isn't set in `CCER` |
| The pin is always high or always low | `CCR` is 0, or larger than `ARR` |
| The LED flickers | The PWM frequency is too low |
| The duty cycle is wrong by a factor | `ARR` was set to the number of ticks instead of ticks − 1, or the timer clock isn't what you assumed |
| The brightness changes unevenly | The eye isn't linear: use gamma correction |
| The servo jitters or the board resets when it moves | The servo is powered from the board, or the grounds aren't connected |
| `HAL_GPIO_WritePin()` has no effect on the pin | The pin belongs to the timer now |

---

## Try It Yourself

1. Calculate `PSC`, `ARR`, and `CCR` for a 20 kHz PWM signal with a 30 % duty cycle at 16 MHz. How many duty cycle steps do you get?
2. Change the fade example to use gamma correction. Does the fade look more even?
3. Lower the PWM frequency of the fade example step by step (raise `PSC`). At which frequency do you start to see flicker? Try moving your eyes past the LED.
4. Connect the external LED from [GPIO Output](../04-gpio-and-interrupts/gpio-output.md#wiring) on PA6 and fade it with TIM3 channel 1 (AF2), in the opposite direction to LD2.
5. With a servo, make B1 step the angle through 1000, 1500, and 2000 µs.

---

⬅️ [Previous: Timers](timers.md) | [⬆️ Timers & PWM](README.md) | [Next: Input Capture](input-capture.md) ➡️
