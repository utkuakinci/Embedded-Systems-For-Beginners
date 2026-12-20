# Timers

So far, the examples have waited by counting in a loop. That has two problems: the CPU can do nothing else while it waits, and the length of the wait depends on the compiler. A **hardware timer** counts on its own, at a known clock, and tells you when the time is up. This lesson shows how a timer counts, how to calculate its settings, and how to let it trigger an interrupt.

## Topics Covered

- Why delay loops are a problem
- The timers of the STM32F446
- Counter, prescaler, and auto-reload value
- Calculating a timer period
- Timer interrupts
- SysTick and `HAL_Delay`

## In Simple Terms

A hardware timer is a **kitchen timer**. Waiting in a delay loop is staring at the clock and doing nothing else. With a kitchen timer, you set it, carry on cooking, and it rings when the time is up. The **prescaler** sets how fast it ticks, and the **auto-reload value** sets how far it counts before it rings.

**Example:** a timer rings every 500 ms and toggles the LED, while the main loop stays free to read the button.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | Uses the on-board LED **LD2** (PA5) and the button **B1** (PC13) |

---

## Why Delay Loops Are a Problem

The blink example from [Your First LED](../03-toolchain-and-setup/first-led.md#part-3-bare-metal-without-generated-code) waits like this:

```c
static void delay(volatile uint32_t count)
{
    while (count > 0U)
    {
        count--;
    }
}
```

- **The length is unknown.** How many clock cycles one pass takes depends on the compiler, the optimization level, and the clock. Change `-Og` to `-O2`, and the LED blinks at a different speed.
- **The CPU is busy.** While it counts, it can't read a button, receive data, or do anything else.
- **Other work makes it longer.** Every interrupt that arrives during the loop adds its own time to the delay.

A timer solves all three. It is a separate counter in hardware, driven by a clock whose frequency you know. The CPU only sets it up and then gets a signal when the time is up.

---

## The Timers of the STM32F446

The chip has 14 timers, in four groups (RM0390, chapters 16 to 19), plus SysTick in the Cortex-M4 core:

| Timers | Type | Counter | What they add |
|--------|------|---------|---------------|
| TIM6, TIM7 | Basic | 16-bit | Only count. Used as time bases and to trigger the DAC |
| TIM2, TIM5 | General-purpose | **32-bit** | 4 channels for PWM, input capture, and output compare |
| TIM3, TIM4 | General-purpose | 16-bit | Like TIM2, with a 16-bit counter |
| TIM9 to TIM14 | General-purpose | 16-bit | 1 or 2 channels |
| TIM1, TIM8 | Advanced | 16-bit | Complementary outputs and dead time, for motor control |
| SysTick | Part of the core | 24-bit | Counts down only. Usually gives the 1 ms tick |

This module uses **TIM2** and **TIM3**. All their registers are described in RM0390, chapter 17.

---

## Counter, Prescaler, and Auto-Reload Value

A timer has three parts:

```mermaid
flowchart LR
    C["Timer clock<br/>16 MHz"] --> P["Prescaler<br/>÷ (PSC + 1)"]
    P --> N["Counter CNT<br/>0, 1, 2 ... ARR"]
    N -- "CNT reaches ARR" --> U["Update event:<br/>CNT back to 0,<br/>UIF flag set"]
```

| Register | Name | Job |
|----------|------|-----|
| `TIMx_PSC` | Prescaler | Divides the timer clock. The counter counts once every PSC + 1 clock cycles |
| `TIMx_CNT` | Counter | Counts up by one at each tick |
| `TIMx_ARR` | Auto-reload register | The highest value. After `ARR`, the counter starts again at 0 |

When the counter passes `ARR` and starts again at 0, the timer produces an **update event**. It sets the flag `UIF` in the status register `TIMx_SR`, and, if you allow it, triggers an interrupt. This is the kitchen timer ringing.

```text
CNT  ARR ┤      /|      /|      /|
         │     / |     / |     / |
         │    /  |    /  |    /  |
         │   /   |   /   |   /   |
       0 ┼──/    |──/    |──/    |──
                 ↑       ↑       ↑
              update  update  update
```

> 💡 Why "+ 1"? Both values start at 0. `PSC = 0` means "divide by 1", and with `ARR = 499` the counter takes the 500 values from 0 to 499.

### The timer clock

The timer counts its own clock, which comes from the APB bus it sits on. TIM2 to TIM7 and TIM12 to TIM14 are on APB1 (see [the clock tree](../02-microcontroller-basics/clocks.md#the-clock-tree-and-prescalers)). There is one rule to remember (RM0390, section 6.2):

- If the APB prescaler is 1, the timer clock is the bus clock.
- If the APB prescaler is more than 1, the timer clock is **twice** the bus clock.

After a reset, the chip runs from the 16 MHz HSI and every prescaler is 1, so **the timers count 16 MHz**. The examples in this module keep that clock. In the clock tree from the clocks lesson, PCLK1 is 45 MHz with an APB1 prescaler of 4, so the timers on APB1 would count 90 MHz.

> ⚠️ In CubeMX, don't calculate with the bus clock. Look at the box **APB1 Timer clocks** in the *Clock Configuration* tab. That is the clock your timer counts.

---

## Calculating a Timer Period

The time between two update events:

```text
                (PSC + 1) × (ARR + 1)
period    =    ───────────────────────
                    timer clock
```

The easiest way is to choose a round **tick** first, then count ticks:

```text
Goal: 500 ms with a 16 MHz timer clock

1. Choose a tick of 1 ms (1 kHz):   PSC + 1 = 16 000 000 / 1 000  = 16 000   →  PSC = 15 999
2. Count 500 ticks:                 ARR + 1 = 500                           →  ARR = 499

Check: 16 000 × 500 / 16 000 000 = 0.5 s
```

Many pairs give the same period. A few more for a 16 MHz timer clock:

| Goal | Tick | PSC | ARR |
|------|------|-----|-----|
| 500 ms | 1 ms | 15 999 | 499 |
| 500 ms | 100 µs | 1 599 | 4 999 |
| 1 ms | 1 µs | 15 | 999 |
| 20 ms (50 Hz) | 1 µs | 15 | 19 999 |

Limits to respect:

- `PSC` is 16 bits on every timer: at most 65 535.
- `ARR` is 16 bits on TIM3 and TIM4 (at most 65 535), and 32 bits on TIM2 and TIM5.
- A smaller tick gives a finer resolution, but the counter fills up sooner.

> 💡 The period can only be as accurate as the clock. The HSI is accurate to about 1 % ([Clocks](../02-microcontroller-basics/clocks.md#is-1--accurate-enough)), so a "500 ms" timer can be off by about 5 ms.

---

## Timer Interrupts

The [timer interrupt example](../examples/05-timer-interrupt/README.md) toggles LD2 every 500 ms from the TIM2 interrupt. It needs the same pieces as the button interrupt in [Interrupts](../04-gpio-and-interrupts/interrupts.md): a clock, the source, the NVIC, and a handler.

### Setting it up with registers

```c
/* Clock: TIM2 is on APB1 */
RCC_APB1ENR |= (1U << 0);                  /* TIM2EN (RM0390, 6.3.13) */

/* Time base */
TIM2_PSC = 16000U - 1U;                    /* 16 MHz / 16000 = 1 kHz */
TIM2_ARR = 500U - 1U;                      /* 500 ticks = 500 ms */
TIM2_CR1 = (1U << 7);                      /* ARPE: a new ARR takes effect at the next update */
TIM2_EGR = (1U << 0);                      /* UG: load PSC and ARR now, reset the counter */
TIM2_SR  = 0U;                             /* UG also set UIF: clear it, or the interrupt fires at once */

/* Interrupt: in the timer, then in the NVIC */
TIM2_DIER = (1U << 0);                     /* UIE: update interrupt enable */
NVIC_IPR_BYTE(TIM2_IRQn) = (uint8_t)(6U << 4);
NVIC_ISER0 = (1U << TIM2_IRQn);            /* TIM2 is interrupt 28 */

TIM2_CR1 |= (1U << 0);                     /* CEN: start counting */
```

| Register | Bit | Meaning | RM0390 |
|----------|-----|---------|--------|
| `TIMx_CR1` | 0 `CEN` | Counter enable: the timer runs | 17.4.1 |
| `TIMx_CR1` | 7 `ARPE` | Auto-reload preload: a new `ARR` waits for the next update | 17.4.1 |
| `TIMx_DIER` | 0 `UIE` | The update event triggers an interrupt | 17.4.4 |
| `TIMx_SR` | 0 `UIF` | Update interrupt flag, set by hardware, cleared by writing 0 | 17.4.5 |
| `TIMx_EGR` | 0 `UG` | Update generation: an update event made by software | 17.4.6 |

Two lines need an explanation:

- **`UG`.** `PSC` is **buffered**: a value written to it only takes effect at the next update event. Without `UG`, the first period would still run with the old prescaler, 0, and be 16 000 times too short. Setting `UG` creates an update event right away.
- **Clearing `UIF`.** That update event also sets `UIF`. If you enable the interrupt without clearing it, the handler runs once immediately.

### The handler

```c
void TIM2_IRQHandler(void)
{
    if ((TIM2_SR & (1U << 0)) != 0U)          /* UIF: update (overflow) */
    {
        TIM2_SR = ~(1U << 0);                  /* clear UIF by writing 0 (rc_w0) */
        GPIOA_ODR ^= (1U << LD2_PIN);
        tick_count++;
    }
}
```

The handler's name comes from the vector table in [common/startup.c](../examples/common/startup.c): position 28, address `0x000000B0` (RM0390, Table 38).

`TIMx_SR` works the other way round from `EXTI_PR`. Its bits are **`rc_w0`**: writing **0** clears a flag, and writing 1 changes nothing. `TIM2_SR = ~(1U << 0)` writes 0 to `UIF` and 1 to all other bits, so it clears only `UIF`.

> ⚠️ Don't write `TIM2_SR &= ~(1U << 0);`. Between reading and writing, the hardware may set another flag, and the write of the old 0 would clear it.

### The main loop is free

```c
while (1)
{
    uint32_t pressed = ((GPIOC_IDR >> B1_PIN) & 1U) == 0U;
    TIM2_ARR = (pressed ? FAST_MS : SLOW_MS) - 1U;
    loop_count++;
}
```

The main loop has no delay. It reads B1 and chooses the period: 100 ms while B1 is held, 500 ms otherwise. In the debugger, `loop_count` grows by millions per second, while `tick_count` grows by 2: the blinking costs the CPU almost nothing.

### Why `ARPE` matters

Without `ARPE`, a new `ARR` takes effect immediately. Imagine the counter is at 300 and the main loop writes `ARR = 99`. The counter never meets 99 on its way up. On a 32-bit timer like TIM2, it counts up to 4 294 967 295 before it starts again at 0. At 1 ms per tick, that is about 49 days without a single interrupt.

With `ARPE` set, the new value waits in a buffer until the next update event, so the current period always ends normally.

---

## The Same with CubeMX and the HAL

1. In *Timers → TIM2*, set *Clock Source* to **Internal Clock**.
2. Open the *Clock Configuration* tab and read **APB1 Timer clocks**. The values below are for 16 MHz. For another clock, calculate `PSC` again.
3. In *Parameter Settings*, set *Prescaler* to **15999**, *Counter Period* (this is `ARR`) to **499**, and *auto-reload preload* to **Enable**.
4. In *NVIC Settings*, enable **TIM2 global interrupt**.
5. Generate the code.

CubeMX writes the setup into `MX_TIM2_Init()`, but it doesn't start the timer. Start it with its interrupt after the init functions:

```c
  /* USER CODE BEGIN 2 */
  HAL_TIM_Base_Start_IT(&htim2);
  /* USER CODE END 2 */
```

Like the EXTI, the HAL handles the flag and calls a weak callback, which you write in `main.c`:

```c
/* USER CODE BEGIN 4 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM2)
    {
        HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
    }
}
/* USER CODE END 4 */
```

One callback serves every timer, so check which one called it. To change the period while the timer runs, use `__HAL_TIM_SET_AUTORELOAD(&htim2, 99);`.

---

## SysTick and `HAL_Delay`

**SysTick** is a small 24-bit timer inside the Cortex-M4 core, so every Cortex-M chip has it. It counts **down** from a reload value to 0, starts again, and can trigger the `SysTick_Handler` exception. The [debounce example](../examples/04-debounce/README.md) already used it, by polling its `COUNTFLAG`.

In a CubeMX project, `HAL_Init()` sets SysTick to interrupt once every millisecond. The handler in `stm32f4xx_it.c` calls `HAL_IncTick()`, which adds 1 to a counter. Everything time-related in the HAL is built on it:

| Function | What it does |
|----------|--------------|
| `HAL_GetTick()` | Returns the counter: milliseconds since `HAL_Init()` |
| `HAL_Delay(ms)` | Waits in a loop until the counter has advanced by `ms`, plus up to 1 ms so that it never waits too little |

`HAL_Delay()` measures time correctly, but it still blocks the CPU, like a delay loop. To wait without blocking, compare timestamps instead, as in [Debouncing](../04-gpio-and-interrupts/debouncing.md#method-2-stable-for-20-ms-without-waiting):

```c
uint32_t last = HAL_GetTick();

while (1)
{
    if ((HAL_GetTick() - last) >= 500U)
    {
        last += 500U;
        HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
    }
    /* free for other work */
}
```

`last += 500U` instead of `last = HAL_GetTick()` keeps the blinking on a fixed 500 ms grid, even if the loop sometimes notices the time a little late.

### SysTick or a hardware timer?

| | SysTick with `HAL_GetTick()` | TIM2 interrupt |
|---|---|---|
| Resolution | 1 ms | Down to one timer clock cycle |
| Timing | Checked when the main loop gets around to it | The handler runs on time, even if the main loop is busy |
| Effort | None: the HAL already runs it | A timer and an interrupt to set up |
| Good for | Blinking, timeouts, debouncing | Exact sampling rates, signals, PWM |

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The timer does nothing | `TIM2EN` in `RCC_APB1ENR` isn't set, or `CEN` isn't set |
| The first period is far too short | `PSC` was written, but no update event loaded it: set `UG` |
| The handler runs once right after start | `UG` set `UIF`, and it wasn't cleared before enabling the interrupt |
| The handler runs again and again, and the main loop stops | `UIF` isn't cleared in the handler |
| Other flags disappear | The flag was cleared with `&=` instead of a direct write |
| After a change of `ARR`, the interrupts stop for a very long time | `ARPE` isn't set, and the counter was already above the new value |
| The period is off by a factor of 2 | The timer clock is twice the APB clock, because the APB prescaler isn't 1 |
| The period is one tick too long | `ARR` was set to the number of ticks instead of ticks − 1 |

---

## Try It Yourself

1. Calculate `PSC` and `ARR` for a 250 ms period with a 16 MHz timer clock. Find two different pairs.
2. Run the example with **TIM3** instead of TIM2. What changes? (Interrupt 29, `TIM3_IRQHandler`, `TIM3EN` is bit 1.)
3. Remove the line that sets `UG`. How long does the first blink last? Why?
4. Remove `ARPE` and press B1 many times. Do you sometimes see the blinking stop? How long would it take to start again?
5. With CubeMX, make LD2 blink once per second using `HAL_GetTick()`, without `HAL_Delay()`, and make B1 toggle it on and off at the same time.

---

[⬆️ Timers & PWM](README.md) | [Next: PWM](pwm.md) ➡️
