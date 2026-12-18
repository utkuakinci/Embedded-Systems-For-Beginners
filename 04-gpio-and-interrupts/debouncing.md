# Debouncing

At the end of [GPIO Input](gpio-input.md), one press of a button sometimes counted as two or more. The code was right, and so was the button: mechanical contacts really do open and close several times in a row before they settle. This lesson makes that visible, then removes the effect in software and with a capacitor.

## Topics Covered

- Why contacts bounce
- Seeing bounce in a counter
- Debouncing in software
- Debouncing with a capacitor

## In Simple Terms

A button press is like a **ball dropped on the floor**: it bounces a few times before it lies still. The microcontroller is fast enough to see every bounce. **Debouncing** means waiting until the ball is at rest before you say "it has landed".

**Example:** you press the button once and the counter may jump by 4. Once your code waits for the level to stay stable for 20 ms, it goes up by 1.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | |
| Push button | Optional: an external button usually bounces more visibly than B1 |
| 10 kΩ resistor and 100 nF capacitor | Optional, for the hardware debounce |

## Wiring

The external button is wired as in [GPIO Input](gpio-input.md#wiring): between **PA10** (D2) and **GND**, with the internal pull-up switched on.

---

## Why Contacts Bounce

Inside a push button, a springy piece of metal hits a contact. Like a ball, it bounces: for a short time it touches, separates, and touches again, before it rests. The same happens, usually less, when you release it.

```text
     released          pressed (bouncing)    pressed (stable)
PC13 ──────────────────┐  ┌─┐ ┌──┐ ┌─┐
  1                    │  │ │ │  │ │ │
  0                    └──┘ └─┘  └─┘ └──────────────────────────────
                       │◄─ a few ms ─►│
```

A typical button settles within a few milliseconds, but cheap or worn buttons can take longer. To the CPU at 16 MHz, one millisecond is 16 000 clock cycles: plenty of time to see each of these edges as a separate press.

Bounce isn't a fault, and you can't buy a button without it. Every program that counts presses, or reacts to edges, has to deal with it.

---

## Seeing Bounce in a Counter

The [debounce example](../examples/04-debounce/README.md) counts the presses of B1 in two ways at the same time:

| Variable | Counts |
|----------|--------|
| `raw_presses` | Every change from 1 to 0, read as often as the loop can, **bounces included** |
| `debounced_presses` | Only presses where the level stayed stable for 20 ms |

You can watch both while the program runs, without stopping it:

1. Start the program with 🐞 **Debug** in CubeIDE, then click **Resume**.
2. Open *Window → Show View → Live Expressions*.
3. Add `raw_presses` and `debounced_presses`.
4. Press B1 ten times.

`debounced_presses` shows 10. `raw_presses` may show 10 too, or more, depending on your button. B1 bounces relatively little, because the schematic of the board (MB1136) shows a capacitor on the button line, which already smooths the signal. To see real bounce, change `B1_PIN` and the port in the example to the external button on PA10, with the internal pull-up switched on.

> 💡 A logic analyzer shows bounce directly, as in the diagram above. You will use one in [Logic Analyzer](../12-debugging/logic-analyzer.md).

---

## Debouncing in Software

The idea is always the same: **don't trust a change until it has lasted long enough.** 20 ms is a common choice: longer than the bounce of almost any button, and shorter than anyone can notice.

### Method 1: wait after the first edge

The simplest way: when the input changes, wait 20 ms and read it again.

```c
if (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_RESET)        /* looks pressed */
{
    HAL_Delay(20);                                                   /* let it settle */
    if (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_RESET)    /* still pressed */
    {
        HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
        while (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_RESET)
        {
            /* wait for the release */
        }
        HAL_Delay(20);                                               /* the release bounces too */
    }
}
```

It works, but the program does nothing else while it waits, and it waits for as long as you hold the button. Fine for a first test, not for a real program.

### Method 2: stable for 20 ms, without waiting

Better: check the button regularly, remember **when** it last changed, and accept the new level only when it hasn't changed for 20 ms. The loop never stops, so it can blink LEDs and read sensors at the same time.

With the HAL, `HAL_GetTick()` returns the milliseconds since start:

```c
    /* USER CODE BEGIN 3 */
    static GPIO_PinState last_read = GPIO_PIN_SET;    /* the most recent reading */
    static GPIO_PinState stable    = GPIO_PIN_SET;    /* the accepted level */
    static uint32_t      last_change = 0;             /* when last_read last changed */

    GPIO_PinState now = HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin);

    if (now != last_read)
    {
        last_read   = now;
        last_change = HAL_GetTick();                  /* it moved: restart the timer */
    }

    if (((HAL_GetTick() - last_change) >= 20U) && (now != stable))
    {
        stable = now;                                 /* unchanged for 20 ms: accept it */
        if (stable == GPIO_PIN_RESET)
        {
            HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);   /* exactly once per press */
        }
    }
  }
  /* USER CODE END 3 */
```

`HAL_GetTick() - last_change` stays correct even when the millisecond counter overflows after about 49 days, because unsigned subtraction wraps around in the same way ([C Basics](../00-prerequisites/c-basics.md#when-the-jar-is-full)).

The register example does the same with a **1 ms tick** from the SysTick timer, which is built into every Cortex-M. Instead of a timestamp, it counts how many consecutive milliseconds the level has been unchanged:

```c
if ((SYST_CSR & (1U << 16)) != 0U)     /* COUNTFLAG: 1 ms has passed (cleared by reading) */
{
    if (raw == last_ms)
    {
        if (stable_ms < DEBOUNCE_MS)
        {
            stable_ms++;
        }
    }
    else
    {
        stable_ms = 0U;                /* it moved: start counting again */
    }
    last_ms = raw;

    if ((stable_ms >= DEBOUNCE_MS) && (raw != debounced))
    {
        debounced = raw;
        if (debounced == 0U)           /* a new, stable press */
        {
            debounced_presses++;
            GPIOA_ODR ^= (1U << LD2_PIN);
        }
    }
}
```

SysTick counts down from a reload value at the CPU clock. With 16 000 − 1 as the reload value and the 16 MHz HSI clock, it wraps around every 1 ms and sets `COUNTFLAG`. You will learn the general-purpose timers in [Timers](../05-timers-and-pwm/timers.md).

---

## Debouncing with a Capacitor

You can also filter the bounce before it reaches the pin, with a resistor and a capacitor (an **RC filter**):

```text
   3.3 V
     │
    ┌┴┐
    │ │ 10 kΩ (pull-up)
    └┬┘
     ├──────────────► PA10 (input, internal pull-up off)
     │
   ──┴──             ┌─────┐
   ─────  100 nF     │ btn │
     │               └──┬──┘
    GND                GND
```

The capacitor is connected across the button (from the pin to GND):

| Event | What happens |
|-------|--------------|
| Press | The button shorts the capacitor, and the pin drops to 0 at once. During a bounce, the contact opens for only microseconds: too short for the 10 kΩ resistor to charge the capacitor noticeably, so the pin stays low |
| Release | The capacitor charges slowly through 10 kΩ. The short bounces at release only interrupt the charging |

The speed is set by the **time constant** τ = R × C = 10 kΩ × 100 nF = **1 ms**. After a release, the pin reaches the 0.7 × VDD threshold after about 1.2 τ, so 1.2 ms. The Schmitt trigger input then switches cleanly once, even though the voltage rises slowly ([GPIO Input](gpio-input.md#high-low-and-the-gap-in-between)).

> 💡 Put a small resistor (about 100 Ω) in series with the button if the capacitor is large. It limits the current spike when the button shorts the charged capacitor.

### Which one to use?

| | Software | Capacitor |
|---|----------|-----------|
| Extra parts | None | One resistor and one capacitor per button |
| Adjustable | Change one number | Change parts |
| CPU time | A little, regularly | None |
| Works with interrupts | Needs care: each bounce can trigger one | Yes: the interrupt sees one clean edge |
| Common in | Most products | Interrupt inputs, wake-up buttons, and as extra safety |

Most projects use software debouncing. Use a capacitor when the pin triggers an interrupt directly, or when the CPU is asleep and the first edge must be clean.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| One press counts twice | No debouncing, or the debounce time is too short |
| A press counts at release too | The edge detection reacts to both directions. Count only the change to "pressed" |
| Fast presses are missed | The debounce time is too long, or Method 1 blocks the loop |
| The program freezes while the button is held | Method 1 waits in a loop for the release |
| The time-based debounce stops working after weeks | Signed arithmetic, or a comparison such as `now > last + 20`, which fails at overflow. Subtract with unsigned values |
| Every bounce triggers an interrupt | Interrupts see every edge. Debounce in the handler or with a capacitor (next lesson) |

---

## Try It Yourself

1. Run the debounce example and press B1 twenty times. Compare `raw_presses` and `debounced_presses`. Then repeat with an external button on PA10.
2. Change `DEBOUNCE_MS` to 1 and to 200. What changes when you press quickly?
3. Change the HAL code so that it reacts to the **release** instead of the press.
4. Extend it: a short press (under 1 s) toggles LD2, a long press (over 1 s) makes it blink fast.
5. Build the RC filter with 10 kΩ and 100 nF on PA10. Is `raw_presses` now equal to `debounced_presses`? Calculate the time constant with 47 kΩ.

---

⬅️ [Previous: GPIO Input](gpio-input.md) | [⬆️ GPIO & Interrupts](README.md) | [Next: Interrupts](interrupts.md) ➡️
