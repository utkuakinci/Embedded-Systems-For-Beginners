# Project: Traffic Light

Run a traffic light with a pedestrian button. The cars have green until someone presses the button. Then the light changes to yellow and red, the pedestrians walk, their green blinks as a warning, and the cars get green again. The heart of the program is a **state machine**, the most useful pattern for any device that goes through fixed steps.

**Do this after:** [04. GPIO & Interrupts](../../04-gpio-and-interrupts/README.md)

## Goals

- Drive three LEDs in the right order
- React to a button with an interrupt
- Structure the program as a state machine

## In Simple Terms

A traffic light is like a board game where a token moves from square to square. Each square has a rule: "stay here 3 seconds" or "stay here until someone presses the button". The token is always on exactly one square, and only the rule of that square matters. The program does the same: a variable remembers the current square (the **state**), and the main loop checks only that square's rule.

**Example:** In the state `CARS_YELLOW`, the only question is "have 3 seconds passed?". The button, the pedestrian lights, and the other states don't matter until the answer is yes.

---

## Hardware Needed

| Part | Quantity | Note |
|------|----------|------|
| Nucleo-F446RE | 1 | |
| LED, red | 2 | Cars and pedestrians |
| LED, yellow | 1 | Cars |
| LED, green | 2 | Cars and pedestrians |
| 330 Ω resistor | 5 | One per LED |
| Push button | 1 | Optional: B1 on the board works too |
| Breadboard and jumper wires | | |

## Wiring

Each LED goes from its pin through a 330 Ω resistor to GND, long leg (anode) towards the pin, as in [GPIO Output](../../04-gpio-and-interrupts/gpio-output.md). Pins from UM1724, Table 19.

| Light | Arduino pin | STM32 pin | Connector |
|-------|-------------|-----------|-----------|
| Cars red | D8 | PA9 | CN5 |
| Cars yellow | D7 | PA8 | CN9 |
| Cars green | D6 | PB10 | CN9 |
| Pedestrians red | D11 | PA7 | CN5 |
| Pedestrians green | D12 | PA6 | CN5 |
| Pedestrian button | D2 | PA10 | CN9, other leg to GND |
| "Wait" light | LD2 | PA5 | on the board |

```
   Nucleo pin ──[330 Ω]──►|── GND        (one for each of the 5 LEDs)
                         LED

   D2 (PA10) ──[button]── GND            (internal pull-up: reads 1 when open)
```

> 💡 D3 (PB3) and D5 (PB4) are skipped on purpose. After reset, they belong to the debug interface (RM0390, section 7.3.1). They can be used as normal pins, but the free pins avoid any surprise.

Each LED takes about (3.3 V − 2.0 V) / 330 Ω ≈ 4 mA, so at most three LEDs at a time (two lights and LD2) stay far below the chip's limits (DS10693, Table 14, explained in [GPIO Output](../../04-gpio-and-interrupts/gpio-output.md)). The 2.0 V is typical for a red LED. Green and yellow LEDs may need a different voltage: check their datasheets.

## How It Works

### The States

```mermaid
stateDiagram-v2
    [*] --> ALL_RED_AFTER_WALK: power-up
    CARS_GREEN --> CARS_YELLOW: button pressed and at least 8 s green
    CARS_YELLOW --> ALL_RED_BEFORE_WALK: 3 s
    ALL_RED_BEFORE_WALK --> WALK: 1 s
    WALK --> WALK_BLINK: 6 s
    WALK_BLINK --> ALL_RED_AFTER_WALK: 4 s
    ALL_RED_AFTER_WALK --> CARS_GREEN: 1 s
```

| State | Cars | Pedestrians | Leaves when |
|-------|------|-------------|-------------|
| `CARS_GREEN` | 🟢 | 🔴 | A request is waiting **and** green has lasted 8 s |
| `CARS_YELLOW` | 🟡 | 🔴 | 3 s have passed |
| `ALL_RED_BEFORE_WALK` | 🔴 | 🔴 | 1 s: cars still crossing can clear the junction |
| `WALK` | 🔴 | 🟢 | 6 s |
| `WALK_BLINK` | 🔴 | 🟢 blinking | 4 s: "don't start crossing now" |
| `ALL_RED_AFTER_WALK` | 🔴 | 🔴 | 1 s: the last pedestrians reach the other side |

The program starts in `ALL_RED_AFTER_WALK`: red for everyone is the safe state, and a second later the cars get green.

One cycle after a button press:

```
time (s)     0          11     18   23
                     8   12        22
             |       |  ||     |   ||
Cars         GGGGGGGGYYYRRRRRRRRRRRRGGG...
Pedestrians  RRRRRRRRRRRRGGGGGGggggRRRR...
             ^ green begins, button pressed: yellow waits for the 8 s minimum
             G green, Y yellow, R red, g blinking green; one character = 1 s
```

### Who Does What

The work is split between three places, and each one is short:

| Code | Runs | Job |
|------|------|-----|
| `SysTick_Handler()` | Every 1 ms (interrupt) | `ms_ticks++`, nothing else |
| `EXTI15_10_IRQHandler()` | When a button is pressed (interrupt) | `crossing_requested = 1` |
| `update()` | Over and over in the main loop | Checks the current state's rule, calls `enter_state()` when it is time |

The interrupts never touch the lights. Only the main loop changes them, so there is one place to look when a light is wrong.

### Time Without Blocking

Instead of `delay(3000)`, each state remembers when it began:

```c
static void enter_state(state_t next)
{
    state = next;
    state_started = ms_ticks;        /* the moment this state began */
    /* ... switch the lights for the new state ... */
}

/* in update(): */
uint32_t elapsed = ms_ticks - state_started;
case CARS_YELLOW:
    if (elapsed >= YELLOW_MS)
    {
        enter_state(ALL_RED_BEFORE_WALK);
    }
    break;
```

The main loop never waits, so it can do other things at the same time: blink the pedestrian green, light the "wait" LED, and react to the button in any state.

> 💡 `ms_ticks - state_started` is correct even when `ms_ticks` wraps around from 4 294 967 295 to 0, after about 49.7 days: unsigned subtraction wraps the same way. `ms_ticks >= state_started + YELLOW_MS` would fail at that moment.

SysTick is set up as in [Debouncing](../../04-gpio-and-interrupts/debouncing.md), with one more bit: **TICKINT** (bit 1 of `SYST_CSR`, PM0214 section 4.5.1) makes it call `SysTick_Handler()` every millisecond instead of only setting `COUNTFLAG`.

### The Buttons Share One Interrupt

PA10 is EXTI line 10, and PC13 is EXTI line 13. Lines 10 to 15 share one vector, so one handler serves both buttons:

```c
void EXTI15_10_IRQHandler(void)
{
    uint32_t pending = EXTI_PR & ((1U << BUTTON_PIN) | (1U << B1_PIN));

    EXTI_PR = pending;               /* clear by writing 1 */
    if (pending != 0U)
    {
        crossing_requested = 1U;
        presses++;
    }
}
```

Line 10 is connected to port A with `SYSCFG_EXTICR3` (bits 11:8 = `0000`, RM0390 section 8.2.5), line 13 to port C with `SYSCFG_EXTICR4`, as in [Interrupts](../../04-gpio-and-interrupts/interrupts.md).

> 💡 **No debouncing needed here.** A bouncing button triggers the interrupt several times, and `presses` counts them all. But setting `crossing_requested` to 1 five times has the same effect as once. When an action is harmless to repeat, bounce doesn't matter. A button that **toggles** something would need [debouncing](../../04-gpio-and-interrupts/debouncing.md).

### The Request Is Cleared When It Is Served

`crossing_requested` goes back to 0 when `WALK` begins, not when the button is pressed. A press during the yellow phase isn't lost, and a press while the pedestrians already walk is remembered for the next cycle. LD2 shows the request, like the "wait" sign on a real crossing.

## Build and Flash

```bash
make          # build build/traffic_light.elf
make flash    # flash with STM32CubeProgrammer
```

The Makefile uses the shared build files in [examples/common/](../../examples/common/README.md): it sets `COMMON = ../../examples/common`.

> ✅ Built automatically by GitHub Actions, which also checks that the SysTick and EXTI15_10 vectors point to the handlers. That proves that it compiles and links, not that it runs: test it on your board.

## Try It

1. After reset, all red lights are on for 1 s, then the cars get green.
2. Press B1 or the external button: LD2 lights up. If the cars have had green for 8 s, yellow starts at once. Otherwise, it starts when the 8 s are reached.
3. Watch the whole cycle. Press again during `WALK`: LD2 lights again, and the next crossing comes after the next 8 s of green.
4. In the debugger, watch `state`, `crossing_requested`, and `presses`. Press the button once and see `presses` jump by more than 1 if the button bounces.

> 💡 While testing, shorten the durations at the top of `main.c`, for example `MIN_GREEN_MS` to 2000.

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| One LED never lights | LED in backwards (long leg must face the pin), or wrong pin: check the table above |
| LEDs very dim | Resistor too large (a 10 kΩ instead of 330 Ω) |
| The external button does nothing, B1 works | Button not between D2 and GND, or both legs on the same side of the breadboard |
| The light changes without a press | Long button wire picks up noise. Add an external 10 kΩ pull-up |
| Everything stops after the first state | `SysTick_Handler` misspelled: the default handler runs and nothing counts `ms_ticks` |
| The cycle is 8 times too slow | `CLKSOURCE` (bit 2) missing: SysTick counts at AHB/8 |

## Try It Yourself

1. Many countries show red and yellow together before green. Add a state `CARS_RED_YELLOW` between `ALL_RED_AFTER_WALK` and `CARS_GREEN`.
2. Add a night mode: hold the button for 3 s to make the car yellow blink and switch everything else off. Hold again to return to normal.
3. Make the green time longer when nobody has pressed for a long time, and shorter when people press often.
4. Replace the `switch` in `update()` with a table: one row per state with its lights, duration, and next state. Which version is easier to change?
5. Add a second car direction with its own three LEDs. Which states do you need now?

---

[⬆️ Projects](../README.md) | [🏠 Home](../../README.md)
