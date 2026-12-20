# Input Capture

The previous lessons used the timer to **make** time: periods and pulses. **Input capture** turns this around and uses the timer to **measure** time: how long a pulse lasts, or how often a signal repeats. The timer stores the counter value at the exact moment an edge arrives, so the measurement doesn't depend on how quickly your code reacts.

## Topics Covered

- Why reading the counter in code isn't exact
- Capturing a timer value on an edge
- Measuring frequency
- Measuring pulse width
- Handling counter overflow

## In Simple Terms

Input capture is a **photo finish camera**. Instead of a person pressing a stopwatch a little too late, the finish line itself freezes the time the moment it is crossed. The software can read the photo afterwards without losing accuracy.

**Example:** an ultrasonic sensor answers with a pulse. The timer freezes the time at its start and at its end, and the difference tells you the distance.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | Generates and measures the signal itself |
| 1 jumper wire | Male-to-male, from D13 to D12 |

## Wiring

The board measures a signal that it generates. TIM2 produces PWM on PA5 (D13), as in [PWM](pwm.md), and TIM3 measures it on PA6 (D12). Connect the two pins with one wire. They are next to each other on the Arduino header CN5 (pins 6 and 5).

```text
   CN5           ┌──────────────────────┐
   pin 6  D13  ──┤ PA5  TIM2_CH1  (out) ├──┐
                 │                      │  │ jumper wire
   pin 5  D12  ──┤ PA6  TIM3_CH1  (in)  ├──┘
                 └──────────────────────┘
```

LD2 is also on D13, so its brightness follows the duty cycle while you measure.

---

## Why Reading the Counter in Code Isn't Exact

The obvious way to measure a pulse is an EXTI interrupt on the pin that reads the counter:

```c
void EXTI9_5_IRQHandler(void)
{
    uint32_t now = TIM3_CNT;   /* read when the code gets here, not when the edge came */
    /* ... */
}
```

Between the edge and the line that reads `CNT`, the CPU has to finish its current instruction, save its registers, and jump to the handler ([Interrupts](../04-gpio-and-interrupts/interrupts.md#what-the-cpu-does)). If another handler is running, it has to wait for it to finish too. The delay changes from edge to edge, so every reading has a different error.

With input capture, the **hardware** copies `CNT` into a register in the same clock cycle as the edge. The interrupt can come later, and the value is still exact.

---

## How Input Capture Works

A timer channel can be an **output**, as for PWM, or an **input**. As an input, it watches its pin:

```mermaid
flowchart LR
    P["PA6"] --> F["Filter and<br/>edge detector"]
    F -- "edge" --> C["CCR1 = CNT<br/>CC1IF = 1"]
    N["Counter CNT<br/>counting 1 µs ticks"] --> C
    C --> I["Interrupt<br/>(if CC1IE = 1)"]
```

At each selected edge, the timer:

1. copies the current value of `CNT` into `CCR1`, the **capture**;
2. sets the flag `CC1IF` in `TIMx_SR`;
3. triggers an interrupt, if `CC1IE` is set in `TIMx_DIER`.

Your code reads `CCR1` when it has time. Reading `CCR1` also clears `CC1IF` (RM0390, section 17.3.5).

If a second edge arrives before you read the first capture, `CCR1` is overwritten and the timer sets `CC1OF`, the **overcapture** flag. One measurement is lost: the signal is too fast for your code.

---

## Measuring Frequency

The time between two rising edges is one period. Capture both and subtract:

```text
              ┌─────┐           ┌─────┐
signal        │     │           │     │
            ──┘     └───────────┘     └────
              ↑                 ↑
CCR1 =     12000             22000

period = 22000 − 12000 = 10000 ticks = 10000 µs  →  frequency = 1 / 10 ms = 100 Hz
```

With 1 µs ticks, the difference is the period in microseconds. The frequency in hertz is `1000000 / period_us`.

## Measuring Pulse Width

Capture on **both** edges. The time from a rising edge to the next falling edge is the high time, or **pulse width**:

```text
              ┌─────┐           ┌─────┐
signal        │     │           │     │
            ──┘     └───────────┘     └────
              ↑     ↑           ↑
CCR1 =     12000  14500       22000

high time = 14500 − 12000 = 2500 µs        duty cycle = 2500 / 10000 = 25 %
```

The channel captures both edges, but `CCR1` doesn't say which edge it was. The pin does: when the handler runs, the pin is already at its new level. High means the last edge was rising.

---

## Setting It Up with Registers

The [input capture example](../examples/05-input-capture/README.md) sets up TIM3 channel 1 like this:

```c
/* PA6: alternate function mode, AF2 = TIM3_CH1 */
GPIOA_MODER &= ~(3U << (6U * 2U));
GPIOA_MODER |=  (2U << (6U * 2U));
GPIOA_AFRL  &= ~(0xFU << (6U * 4U));
GPIOA_AFRL  |=  (2U   << (6U * 4U));

TIM3_PSC = 16U - 1U;                       /* 1 MHz: one tick = 1 us */
TIM3_ARR = 0xFFFFU;                        /* count the full 16-bit range */
TIM3_EGR = (1U << 0);                      /* UG: load PSC now */

/* CC1S = 01: channel 1 is an input, connected to TI1 (the pin PA6). No prescaler, no filter. */
TIM3_CCMR1 &= ~0xFFU;
TIM3_CCMR1 |=  (1U << 0);

/* CC1P = 1 and CC1NP = 1: capture on both edges. CC1E: enable the capture. */
TIM3_CCER |= (1U << 1) | (1U << 3) | (1U << 0);

TIM3_SR   = 0U;
TIM3_DIER = (1U << 1);                     /* CC1IE: interrupt on every capture */
NVIC_IPR_BYTE(TIM3_IRQn) = (uint8_t)(4U << 4);
NVIC_ISER0 = (1U << TIM3_IRQn);            /* TIM3 is interrupt 29 */

TIM3_CR1 = (1U << 0);                      /* CEN */
```

`CCMR1` has a different meaning for an input channel (RM0390, section 17.4.7):

| Field | Bits | Value here | Meaning |
|-------|------|------------|---------|
| `CC1S` | 1:0 | `01` | Input, from the channel's own pin (TI1). Can only be changed while `CC1E` = 0 |
| `IC1PSC` | 3:2 | `00` | Capture every edge. `01`, `10`, `11`: only every 2nd, 4th, or 8th edge |
| `IC1F` | 7:4 | `0000` | No filter. Higher values ignore pulses shorter than a few samples, against noise |

The edge is selected with two bits in `CCER` (RM0390, section 17.4.9):

| `CC1NP` | `CC1P` | Captures on |
|---------|--------|-------------|
| 0 | 0 | Rising edges |
| 0 | 1 | Falling edges |
| 1 | 1 | Both edges |

### The handler

```c
void TIM3_IRQHandler(void)
{
    uint32_t sr = TIM3_SR;

    if ((sr & (1U << 1)) != 0U)                /* CC1IF: an edge was captured */
    {
        uint16_t now = (uint16_t)TIM3_CCR1;    /* reading CCR1 also clears CC1IF */

        if ((sr & (1U << 9)) != 0U)            /* CC1OF: overcapture */
        {
            TIM3_SR = ~(1U << 9);
            missed_count++;
        }

        if (((GPIOA_IDR >> CAPTURE_PIN) & 1U) != 0U)
        {
            period_us = (uint16_t)(now - last_rise);   /* rising edge: one full period since the last one */
            last_rise = now;
        }
        else
        {
            high_us = (uint16_t)(now - last_rise);     /* falling edge: end of the high time */
        }
        capture_count++;
    }
}
```

Add `period_us` and `high_us` to **Live Expressions**. They show 10000 and 2500. Press B1 to change the duty cycle to 50 % and 75 %: `high_us` follows, and `period_us` stays the same.

---

## Handling Counter Overflow

TIM3 counts to 65 535 and then starts again at 0. With 1 µs ticks, this happens every 65.536 ms, so sooner or later an edge falls after the wrap:

```text
last_rise = 64000
now       =  8464   (the counter wrapped around in between)

now − last_rise as a normal number:   8464 − 64000 = −55536    wrong
the same as uint16_t:                 (uint16_t)(−55536) = 10000    right
```

Subtraction with unsigned 16-bit numbers wraps around in the same way as the counter, so the difference is right as long as **less than one full counter period** lies between the two edges ([C Basics](../00-prerequisites/c-basics.md#when-the-jar-is-full)). That is why the handler stores `last_rise` as `uint16_t` and casts the result.

> ⚠️ The cast only works because `ARR` is 0xFFFF. With a smaller `ARR`, the counter wraps before it reaches 65 535, and the simple subtraction is wrong.

For longer times, there are three options:

| Option | Longest time between edges | Cost |
|--------|----------------------------|------|
| Larger tick: `PSC = 159` gives 10 µs ticks | 655 ms | 10 times coarser |
| A 32-bit timer: TIM2 or TIM5, with `uint32_t` | About 71 minutes at 1 µs | Only two such timers |
| Count the overflows with the update interrupt, and add 65 536 per overflow | Unlimited | More code: an overflow and a capture can happen at almost the same moment, and the order must be handled carefully |

---

## The Same with CubeMX and the HAL

1. Click **PA6** and choose **TIM3_CH1**.
2. In *Timers → TIM3*, set *Channel1* to **Input Capture direct mode**. "Direct" means the channel's own pin.
3. In *Parameter Settings*, set *Prescaler* to **15** and *Counter Period* to **65535**. Under *Input Capture Channel 1*, set *Polarity Selection* to **Both Edges**.
4. In *NVIC Settings*, enable **TIM3 global interrupt**.
5. Set up TIM2 as in [PWM](pwm.md#the-same-with-cubemx-and-the-hal), with *Counter Period* **9999** and *Pulse* **2500**.
6. Generate the code.

```c
/* USER CODE BEGIN 0 */
volatile uint32_t period_us;
volatile uint32_t high_us;
static uint16_t last_rise;
/* USER CODE END 0 */

/* ... */

  /* USER CODE BEGIN 2 */
  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
  HAL_TIM_IC_Start_IT(&htim3, TIM_CHANNEL_1);
  /* USER CODE END 2 */

/* ... */

/* USER CODE BEGIN 4 */
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
    if ((htim->Instance == TIM3) && (htim->Channel == HAL_TIM_ACTIVE_CHANNEL_1))
    {
        uint16_t now = (uint16_t)HAL_TIM_ReadCapturedValue(htim, TIM_CHANNEL_1);

        if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_6) == GPIO_PIN_SET)
        {
            period_us = (uint16_t)(now - last_rise);
            last_rise = now;
        }
        else
        {
            high_us = (uint16_t)(now - last_rise);
        }
    }
}
/* USER CODE END 4 */
```

`htim->Channel` tells you which channel captured, since one callback serves all channels of all timers.

> 💡 The timers also have a **PWM input mode** (RM0390, section 17.3.6) that measures period and pulse width with two channels on the same pin: one captures the rising edges, the other the falling edges, and the counter restarts at each period. It needs no pin reading, but more setup. CubeMX offers it as *Combined Channels → PWM Input on CH1*.

---

## Example: An Ultrasonic Distance Sensor

A common ultrasonic sensor module, the HC-SR04, works like this: you send it a short trigger pulse, it sends out a burst of ultrasound, and it answers with a pulse on its *Echo* pin. The pulse lasts as long as the sound took to reach an obstacle and come back.

```text
distance = pulse width × speed of sound / 2

speed of sound ≈ 343 m/s = 0.0343 cm/µs

distance in cm ≈ pulse width in µs / 58
```

A 1160 µs echo pulse means about 20 cm. Measuring the echo pulse is exactly the pulse width measurement from this lesson. The sensor needs 5 V, and its echo output is 5 V too, so connect it to a 5 V tolerant (FT) pin such as PA6 ([GPIO Input](../04-gpio-and-interrupts/gpio-input.md)). The full sensor is covered in [Sensors](../08-sensors-and-actuators/sensors.md).

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| `CCR1` never changes | The pin isn't in alternate function mode with the right AF, `CC1E` isn't set, or the counter isn't running |
| `CC1S` can't be changed | `CC1E` was set first. Configure `CCMR1` before enabling the channel |
| Wildly wrong values now and then | The difference wasn't calculated as `uint16_t`, or `ARR` isn't 0xFFFF |
| Wrong values for slow signals | More than one counter period lies between the edges: use a larger tick or a 32-bit timer |
| `missed_count` grows | The signal is faster than the handler can read the captures |
| Extra captures on a noisy signal | No input filter: set `IC1F` |
| Period and pulse width swapped | The edge was guessed from the wrong pin, or the pin was read too late, after the next edge |

---

## Try It Yourself

1. Change the PWM frequency in the example to 1 kHz (`PWM_PERIOD` 1000). Do `period_us` and `high_us` follow?
2. Calculate the frequency in hertz from `period_us` and show it as a new variable in Live Expressions.
3. Raise `PWM_PERIOD` to 100 000 µs (10 Hz) on TIM2, which is 32-bit. What happens to `period_us`? Fix it with a larger tick on TIM3.
4. Capture on rising edges only, and measure only the period. Is `high_us` still needed?
5. Pull the wire out of D13 and touch it a few times to a GND pin. Watch `capture_count` and the results: why are they unpredictable? (Think of [floating inputs](../04-gpio-and-interrupts/gpio-input.md#floating-inputs-and-pull-resistors) and [Debouncing](../04-gpio-and-interrupts/debouncing.md).)

---

⬅️ [Previous: PWM](pwm.md) | [⬆️ Timers & PWM](README.md) | [Next: Watchdog](watchdog.md) ➡️
