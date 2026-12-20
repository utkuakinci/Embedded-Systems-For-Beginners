# Watchdog

A device in the field has no one to press its reset button. If its program gets stuck because of a bug, a missing sensor, or electrical noise, it stays stuck. A **watchdog** is a timer that resets the chip unless the program keeps telling it, again and again, that everything is fine. This lesson shows how to set it up, where to refresh it, and how to find out after a reset that the watchdog caused it.

## Topics Covered

- Why programs hang
- How a watchdog timer works
- The independent watchdog (IWDG)
- Calculating the timeout
- Where to refresh the watchdog
- Finding the reset cause
- The window watchdog (WWDG)

## In Simple Terms

A watchdog is a **dead man's switch** on a train. The driver must press a pedal every few seconds. If they stop pressing, perhaps because they fell asleep, the train brakes automatically. Your program presses the pedal by refreshing the watchdog. If it stops, the chip resets itself.

**Example:** the program gets stuck in an endless loop. A second later, the watchdog resets the chip, and the device works again.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | Uses the on-board LED **LD2** (PA5) and the button **B1** (PC13) |

---

## Why Programs Hang

Some common reasons:

- **Waiting for something that never comes.** `while (!(SPI1->SR & SPI_SR_RXNE)) {}` waits for a byte. If the sensor is unplugged, it waits forever.
- **A fault.** A wrong pointer causes a HardFault. The fault handler from the [startup code](../03-toolchain-and-setup/startup-and-linker-script.md) is an endless loop.
- **An interrupt that never stops.** A flag that isn't cleared starts the handler again and again ([Interrupts](../04-gpio-and-interrupts/interrupts.md#writing-the-handler)), and the main loop never runs.
- **Electrical noise.** A spike on the supply can upset the CPU or change a value in RAM.

You should fix the bugs, of course. But some of these causes are outside your control, and a bug you haven't found yet can't be fixed. The watchdog is the **last line of defense**: it doesn't prevent a hang, but it makes sure the device doesn't stay hung.

---

## How a Watchdog Works

A watchdog is a down-counter with one special property: when it reaches 0, it resets the whole chip.

```mermaid
flowchart LR
    S["Start:<br/>counter = reload value"] --> D["Counts down"]
    D -- "program refreshes" --> S
    D -- "reaches 0" --> R["Reset of the chip"]
```

- The program starts the watchdog once.
- From then on, it must **refresh** it regularly, which sets the counter back to the reload value. This is also called "kicking" or "feeding" the watchdog.
- If the program hangs, the refreshes stop, the counter reaches 0, and the chip resets.
- After the reset, the program starts from the beginning, as after power-on.

The STM32F446 has two watchdogs: the **independent watchdog** (IWDG), which this lesson uses, and the **window watchdog** (WWDG), described at the end.

---

## The Independent Watchdog (IWDG)

The IWDG is "independent" because it has its own clock: the **LSI**, a 32 kHz RC oscillator inside the chip (RM0390, chapter 20). Even if the main clock fails, or the program switches it off by mistake, the watchdog keeps counting.

```mermaid
flowchart LR
    L["LSI<br/>about 32 kHz"] --> P["Prescaler<br/>÷ 4 ... ÷ 256<br/>(IWDG_PR)"]
    P --> C["12-bit down-counter<br/>starts at IWDG_RLR"]
    C -- "reaches 0" --> R["Reset"]
    K["IWDG_KR = 0xAAAA"] -. "reload" .-> C
```

It has only four registers:

| Register | Offset | Job |
|----------|--------|-----|
| `IWDG_KR` | `0x00` | Key register: everything is done by writing a key into it |
| `IWDG_PR` | `0x04` | Prescaler: 0 = ÷ 4, 1 = ÷ 8, ... 6 = ÷ 256 |
| `IWDG_RLR` | `0x08` | Reload value, 0 to 4095 |
| `IWDG_SR` | `0x0C` | Status: a new `PR` or `RLR` is still being taken over |

The keys (RM0390, section 20.3.2):

| Key | Effect |
|-----|--------|
| `0xCCCC` | Starts the watchdog |
| `0xAAAA` | Refresh: reloads the counter with `RLR` |
| `0x5555` | Unlocks `PR` and `RLR` for writing |

The keys protect the watchdog: a program that runs wild is very unlikely to write exactly `0xAAAA` to exactly this address.

> ⚠️ **Once started, the IWDG can't be stopped**, except by a reset. Starting it also forces the LSI on, and the LSI can't be switched off while the watchdog runs (RM0390, section 6.2.9).

---

## Calculating the Timeout

```text
              4 × 2^PR × (RLR + 1)
timeout   =  ──────────────────────
                     f_LSI
```

The example uses `PR = 3` (÷ 32) and `RLR = 999`:

```text
32 kHz / 32 = 1 kHz         →  the counter counts down once per millisecond
RLR + 1 = 1000 counts       →  timeout = 1000 ms
```

The longest timeout with ÷ 32 is 4096 ms, and with ÷ 256 it is about 32 s (RM0390, Table 121).

### The LSI isn't accurate

The 32 kHz is only typical. The datasheet allows **17 kHz to 47 kHz** (DS10693, Table 42). The "1 s" timeout can really be anything from about 0.68 s to 1.9 s.

So choose the timeout with a wide margin: if your main loop takes at most 100 ms, a timeout of 0.5 s to 1 s is reasonable. A timeout that only just fits works on your desk and resets the device in a cold winter.

---

## Setting It Up with Registers

The [watchdog example](../examples/05-watchdog/README.md) starts the IWDG like this:

```c
static void watchdog_start(void)
{
    DBGMCU_APB1_FZ |= (1U << 12);       /* DBG_IWDG_STOP: pause while the debugger halts the CPU */

    IWDG_KR  = KEY_START;               /* 0xCCCC: starts the LSI and the watchdog */
    IWDG_KR  = KEY_UNLOCK;              /* 0x5555 */
    IWDG_PR  = 3U;                      /* divider /32 */
    IWDG_RLR = 1000U - 1U;              /* 1000 counts of 1 ms = 1 s */
    while (IWDG_SR != 0U)               /* wait until both values are taken over */
    {
    }
    IWDG_KR  = KEY_REFRESH;             /* 0xAAAA */
}
```

The IWDG runs in its own clock domain, so a new `PR` or `RLR` takes a few LSI cycles to arrive. The bits `PVU` and `RVU` in `IWDG_SR` are 1 until then (RM0390, section 20.4.4).

The main loop refreshes the watchdog once per pass:

```c
while (1)
{
    GPIOA_ODR ^= (1U << LD2_PIN);
    delay_ms(250U);

    if (((GPIOC_IDR >> B1_PIN) & 1U) == 0U)
    {
        while (1)                           /* the simulated bug: stuck forever */
        {
        }
    }

    IWDG_KR = KEY_REFRESH;                  /* everything went well this pass */
}
```

Press B1: LD2 stops blinking, and about a second later the chip resets.

### The watchdog and the debugger

By default, the IWDG keeps counting while the debugger halts the CPU at a breakpoint (RM0390, section 33.16.4). Stop at a breakpoint for more than a second, and the chip resets under your hands. The bit `DBG_IWDG_STOP` in `DBGMCU_APB1_FZ` pauses the watchdog whenever the core is halted. Without a debugger, it has no effect.

---

## Where to Refresh the Watchdog

A refresh says "everything is fine". Put it where that is actually true.

| Where | Good idea? |
|-------|------------|
| Once per pass of the main loop, after the real work | ✅ If any part of the loop hangs, the refresh stops |
| In a timer interrupt | ❌ Interrupts keep running when the main loop hangs, so the watchdog never fires |
| Inside a waiting loop, "so that it doesn't reset" | ❌ This hides exactly the hang the watchdog is there for |
| Scattered in many places | ❌ Any one of them may keep the watchdog happy while the rest is stuck |

If the program has several jobs, for example in an [RTOS](../10-rtos/README.md), let each job set a flag when it has run, and refresh only when all flags are set:

```c
volatile uint32_t alive_flags;              /* each job sets its own bit */

#define ALIVE_SENSOR  (1U << 0)
#define ALIVE_COMMS   (1U << 1)
#define ALIVE_ALL     (ALIVE_SENSOR | ALIVE_COMMS)

/* in the main loop */
if ((alive_flags & ALIVE_ALL) == ALIVE_ALL)
{
    alive_flags = 0U;
    IWDG_KR = 0xAAAAU;
}
```

> 💡 If the program's start takes longer than the timeout, for example because it waits for a slow sensor, either start the watchdog after that, or refresh it during the start.

---

## Finding the Reset Cause

A watchdog reset looks like any other start: `main()` runs from the beginning. To tell the difference, the RCC keeps a **reset flag** for each cause in `RCC_CSR` (RM0390, section 6.3.21). The flags survive the reset, and stay set until you clear them by writing 1 to `RMVF`.

| Bit | Flag | Reset caused by |
|-----|------|-----------------|
| 31 | `LPWRRSTF` | Low-power management |
| 30 | `WWDGRSTF` | Window watchdog |
| 29 | `IWDGRSTF` | Independent watchdog |
| 28 | `SFTRSTF` | Software (`NVIC_SystemReset()`) |
| 27 | `PORRSTF` | Power-on or power-down |
| 26 | `PINRSTF` | The NRST pin, for example the black reset button B2 |
| 25 | `BORRSTF` | Brownout: the supply voltage dropped too low |

```c
if ((RCC_CSR & (1U << 29)) != 0U)           /* IWDGRSTF */
{
    started_by_watchdog = 1U;
    for (uint32_t i = 0U; i < 20U; i++)     /* 10 quick flashes */
    {
        GPIOA_ODR ^= (1U << LD2_PIN);
        delay_ms(50U);
    }
}
RCC_CSR |= (1U << 24);                      /* RMVF: clear all reset flags */
```

Check the specific flags first. Every internal reset also pulls the NRST pin low for a moment (RM0390, section 6.1), so `PINRSTF` is often set together with the real cause.

A real device would do more than blink: count the watchdog resets, store the count, or report it. A device that resets every few minutes "works", but it has a problem you want to know about.

---

## The Same with CubeMX and the HAL

1. In *System Core → IWDG*, check **Activated**.
2. Set *IWDG counter clock prescaler* to **32** and *IWDG down-counter reload value* to **999**.
3. Generate the code.

`MX_IWDG_Init()` starts the watchdog as soon as it runs, during the start of `main()`. Refresh it in the main loop:

```c
  /* USER CODE BEGIN 2 */
  if (__HAL_RCC_GET_FLAG(RCC_FLAG_IWDGRST))
  {
      /* the last reset came from the watchdog */
  }
  __HAL_RCC_CLEAR_RESET_FLAGS();
  /* USER CODE END 2 */

  while (1)
  {
    /* USER CODE BEGIN 3 */
    /* ... the real work ... */
    HAL_IWDG_Refresh(&hiwdg);
  }
  /* USER CODE END 3 */
```

To pause the watchdog at breakpoints, add `__HAL_DBGMCU_FREEZE_IWDG();` before `MX_IWDG_Init()`, in `USER CODE BEGIN Init`.

---

## The Window Watchdog (WWDG)

The WWDG adds a second rule: refreshing **too early** also causes a reset. The refresh must come inside a time window.

```text
counter   0x7F ...........  window value  ...........  0x3F
          |── refresh here: RESET ──|── refresh here: OK ──|── too late: RESET
```

This catches a different kind of bug: a program that runs too fast, for example because it skips a part of its work, or because it is stuck in a small loop that happens to contain the refresh.

| | IWDG | WWDG |
|---|---|---|
| Clock | LSI, independent of the main clock | APB1 clock |
| Resets when the refresh is | Too late | Too late **or** too early |
| Accuracy of the timing | Poor (LSI tolerance) | As good as the main clock |
| Early warning interrupt | No | Yes, just before the reset |
| Keeps running when the main clock fails | Yes | No |
| Good for | Catching any hang | Checking that the program keeps its timing |

For most projects, the IWDG is the right start. The WWDG is described in RM0390, chapter 21.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The board resets every time you stop at a breakpoint | `DBG_IWDG_STOP` isn't set |
| The board resets over and over, right after start | The start takes longer than the timeout, or the main loop does |
| The watchdog never fires, although the main loop is stuck | The refresh is in an interrupt |
| The timeout is different from the calculation | The LSI is between 17 and 47 kHz, not exactly 32 kHz |
| `PR` and `RLR` keep their old values | `0x5555` wasn't written first, or the next write came before `IWDG_SR` was 0 |
| The program can't tell a watchdog reset from a button reset | The reset flags were never cleared, so they pile up from earlier resets |
| The watchdog can't be switched off in a part of the program | It can't be stopped once started. That is the point |

---

## Try It Yourself

1. Change the timeout to 2 s. Which values of `PR` and `RLR` work? Is there more than one pair?
2. Lower the timeout to 200 ms without changing the main loop. What happens, and why?
3. Move the refresh into a TIM2 interrupt, as in [Timers](timers.md#timer-interrupts). Press B1. Does the watchdog still help?
4. Count the watchdog resets in a variable. Why is it 0 after every reset? (Look at what the startup code does with `.bss`.) Where could you keep it instead?
5. In a CubeMX project, call `NVIC_SystemReset()` when B1 is pressed. After the reset, which flags in `RCC_CSR` are set? Is `PINRSTF` among them?

---

⬅️ [Previous: Input Capture](input-capture.md) | [⬆️ Timers & PWM](README.md)
