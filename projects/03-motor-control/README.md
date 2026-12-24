# Project: Motor Control

Control the speed and direction of a DC motor with a potentiometer. The [module 08 example](../../examples/08-dc-motor/README.md) already makes a motor turn. This project adds what a motor controller needs before anyone should trust it: a filtered input, gradual speed changes, a start interlock, a latching emergency stop, and a watchdog. Each of these takes only a few lines, but together they decide what the motor does when something goes wrong.

**Do this after:** [08. Sensors & Actuators](../../08-sensors-and-actuators/README.md)

## Goals

- Read and filter a potentiometer
- Set the motor speed with PWM through a motor driver
- Stop the motor safely when something goes wrong

## In Simple Terms

Think of a table saw in a workshop. If the power fails while the switch is on, the saw must **not** start again by itself when the power comes back: someone might have a hand near the blade. The operator first has to switch it off, then on again. The red emergency button stops the blade at once and stays pressed in until someone deliberately resets it.

**Example:** In this project, the knob is the switch. If the board resets while the knob is at full speed, the motor stays still and the terminal says `waiting: turn the knob to the middle to start`. Only after the knob has passed through "stop" does turning it start the motor.

---

## Hardware Needed

| Part | Quantity | Note |
|------|----------|------|
| Nucleo-F446RE | 1 | |
| TB6612FNG breakout board | 1 | As in [Motors](../../08-sensors-and-actuators/motors.md) |
| Small DC motor | 1 | Up to 1.0 A continuous at VM ≥ 4.5 V (TB6612FNG datasheet, "Operating Range") |
| Motor supply | 1 | For example 4 AA batteries: within VM = 2.5 V to 13.5 V |
| Potentiometer, 10 kΩ | 1 | |
| Breadboard and jumper wires | | |

## Wiring

The same as the [module 08 example](../../examples/08-dc-motor/README.md), with one change: **STBY goes to D4 instead of 3V3**, so the program can switch the driver off. Pins from UM1724, Table 19.

| TB6612FNG board | Connect to | Note |
|------------------|------------|------|
| VCC | 3V3 (CN6) | Logic supply |
| GND | GND of the Nucleo **and** of the motor supply | Common ground |
| VM | + of the motor supply | |
| **STBY** | **D4 (PB5, CN9)** | High = driver on, low = standby |
| PWMA | D12 (PA6, CN5) | Speed: TIM3 channel 1, 20 kHz |
| AIN1 | D7 (PA8, CN9) | Direction |
| AIN2 | D8 (PA9, CN5) | Direction |
| AO1, AO2 | The two motor wires | |

| Potentiometer pin | Nucleo |
|-------------------|--------|
| One outer pin | 3V3 |
| Middle pin | A0 (PA0, CN8) |
| Other outer pin | GND |

B1 on the board is the emergency stop. LD2 shows the state.

> ⚠️ Never power the motor from the Nucleo's 3V3 or 5V pins. Only the control signals and the common GND go to the Nucleo.

## How It Works

### From the Knob to the Motor

```mermaid
flowchart LR
    P[Potentiometer] --> A[ADC<br/>0..4095]
    A --> F[Filter<br/>EMA, 1/8]
    F --> D[Dead zone<br/>-> target<br/>-800..+800]
    D --> R[Ramp<br/>16 per 10 ms]
    R --> M[IN1, IN2, PWM<br/>-> TB6612FNG]
```

Every 10 ms, `control_step()` runs this chain once:

| Step | What it does | Why |
|------|--------------|-----|
| ADC | Reads A0 | |
| Filter | `ema += raw - ema / 8`, from [Filtering](../../06-analog/filtering.md) | A potentiometer's wiper is noisy, especially when it is worn. The filter smooths it, with a time constant of about 80 ms (8 steps of 10 ms) |
| Dead zone | ±200 counts around the middle mean 0 | Without it, the middle position would never be exactly 0, and the motor would creep |
| Ramp | `speed` follows `target` by at most 16 per step | A motor that reverses at once draws a large current spike. 0 to full speed takes 0.5 s |
| Output | Direction pins and PWM duty | The TB6612FNG truth table, below |

### The States

```mermaid
stateDiagram-v2
    [*] --> WAIT_FOR_ZERO: power-up or reset
    WAIT_FOR_ZERO --> RUNNING: knob in the middle
    RUNNING --> EMERGENCY_STOP: B1 pressed
    WAIT_FOR_ZERO --> EMERGENCY_STOP: B1 pressed
    EMERGENCY_STOP --> WAIT_FOR_ZERO: B1 released for 50 ms,<br/>braked for 0.5 s
```

| State | Motor | Driver | LD2 |
|-------|-------|--------|-----|
| `WAIT_FOR_ZERO` | Stopped (outputs off) | On | Blinks slowly (1 Hz) |
| `RUNNING` | Follows the knob | On | On |
| `EMERGENCY_STOP` | Short brake for 0.5 s, then standby | Off after 0.5 s | Blinks fast (5 Hz) |

**Start interlock.** `WAIT_FOR_ZERO` only moves on when the target is 0, meaning the knob is in the dead zone. After every power-up, every reset, and every emergency stop, the knob has to pass through "stop" before the motor moves.

**Emergency stop.** B1 is checked at the start of every step, before anything else. A press acts at once, in any state: no debouncing, because the first contact is real and every millisecond counts. The **release** is debounced: B1 must stay released for 50 ms, otherwise a bounce could end the stop. After the release the program doesn't go back to `RUNNING`, but to `WAIT_FOR_ZERO`. The stop **latches**: letting go of the button alone never starts the motor.

**Braking, then standby.** The short brake (IN1 = IN2 = high) connects both motor wires together, and the motor's own voltage slows it down quickly. After 0.5 s, STBY goes low and all outputs switch off.

| IN1 | IN2 | PWM | STBY | Outputs | Mode |
|-----|-----|-----|------|---------|------|
| H | L | H | H | OUT1 high, OUT2 low | Forward (CW) |
| L | H | H | H | OUT1 low, OUT2 high | Backward (CCW) |
| H | H | x | H | Both low | Short brake |
| L | L | H | H | Off (high impedance) | Stop: the motor coasts |
| x | x | x | L | Off (high impedance) | Standby |

From the TB6612FNG datasheet, "H-SW Control Function".

> 💡 When the direction changes, `motor_drive()` always switches the pin that goes **low** first. From forward (H L) to backward (L H), the outputs pass through L L, "stop". The other order would pass through H H, a short brake, for a moment.

### The Watchdog

The main loop refreshes the independent watchdog on every pass, as in [Watchdog](../../05-timers-and-pwm/watchdog.md). If the program hangs anywhere, the refreshes stop and the IWDG resets the chip:

```
t = 4 × 2^PR × (RLR + 1) / f_LSI = 4 × 1 × 800 / 32 kHz = 100 ms     (RM0390, section 20.3)
```

The LSI runs at 17 to 47 kHz (DS10693, Table 42), so the real timeout is somewhere between 68 and 188 ms. The loop refreshes far more often than that: even a status line, the slowest part, takes only a few milliseconds.

What makes the watchdog **safe** is what happens next:

1. During and after the reset, every STM32 pin is an input without pull resistor (RM0390, section 7.3.1). The program no longer drives STBY, IN1, IN2, or PWM.
2. These four inputs of the TB6612FNG have **internal 200 kΩ pull-down resistors** (datasheet, "Pin Functions"). They pull STBY low.
3. STBY low = standby: all outputs off. The motor coasts to a stop.
4. The program starts again in `WAIT_FOR_ZERO`, prints `restarted by the watchdog`, and waits for the knob.

This is why STBY is on a pin and not on 3V3. With STBY on 3V3, the driver would stay on during a reset, and the outputs would depend on the pull-downs of IN1, IN2, and PWM alone. With STBY on a pin, a reset always means standby, and the program can also switch the driver off on purpose.

> ⚠️ Some breakout boards add their own resistors to the inputs. Check your board's schematic: a pull-up on STBY would keep the driver on during a reset.

To test it, set `simulate_hang` to 1 in the debugger and let the program run: the loop stops refreshing, and the board resets. `DBG_IWDG_STOP` keeps the watchdog from firing while the debugger has the CPU halted (RM0390, section 33.16.4).

### What This Project Doesn't Protect Against

| Danger | Status | What a real product adds |
|--------|--------|--------------------------|
| A stalled or blocked motor | Not detected | Current measurement, for example a shunt resistor and an ADC channel |
| An overheating driver | The TB6612FNG has a built-in thermal shutdown (datasheet, "Thermal shutdown circuit") | Don't rely on it: its own datasheet says it doesn't protect in all cases |
| A broken potentiometer wire | Not detected: a floating ADC input reads random values | Resistors in series with the pot's outer pins, so that valid readings never reach 0 or 4095. A reading at an end means a broken wire |
| A program that runs but is wrong | Not detected by the watchdog | Plausibility checks, tests |

## Build and Flash

```bash
make          # build build/motor_control.elf
make flash    # flash with STM32CubeProgrammer
```

The [Makefile](Makefile) builds the UART driver from the [module 08 example](../../examples/08-temperature-sensor/README.md) folder, like the [temperature display](../02-temperature-display/README.md) does.

> ✅ Built automatically by GitHub Actions, which also checks the SysTick vector. That proves that it compiles and links, not that it runs: test it on your board.

## Try It

1. Turn the knob all the way to one side, then press the reset button B2. The motor stays still. The terminal (115200 baud) shows:
   ```
   Motor control
   waiting: turn the knob to the middle to start
   WAIT  pot 4095  target 800  speed 0
   ```
2. Turn the knob to the middle: `running` appears and LD2 stays on. Turn it slowly: the motor speeds up. Four times per second you see a line like `RUN   pot 3100  target 369  speed 369`.
3. Turn the knob quickly from one end to the other. `speed` follows `target` within half a second, through 0.
4. At full speed, press B1. The motor brakes hard, LD2 blinks fast. Release B1: nothing starts. Turn the knob to the middle: `running` again.
5. In the debugger, set `simulate_hang` to 1 and continue. About 0.1 s later the board resets, the motor stops, and the terminal says `restarted by the watchdog`.

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The motor never starts, LD2 blinks slowly | The knob never reaches the dead zone: middle pin not on A0, or outer pins not on 3V3 and GND |
| LD2 blinks fast all the time | B1 reads as pressed: wrong pin, or something connected to PC13 |
| Terminal works, motor silent in `RUN` | STBY not on D4: the internal pull-down keeps the driver in standby. Or VM has no power, or the grounds aren't joined |
| The board resets every fraction of a second | Something in the loop blocks for longer than 68 ms: a long `while` or a slow print. The watchdog does its job |
| The motor turns the wrong way | Swap the two motor wires, or swap AIN1 and AIN2 |
| The motor hums but doesn't turn at low speed | Normal for small motors: the dead zone could start at a higher duty instead of 0 |

## Try It Yourself

1. Add a second emergency stop: an external button on D2 (PA10) with an interrupt. Which is faster to react, the interrupt or the check every 10 ms? Does the difference matter for a motor?
2. Implement the broken-wire check: add 1 kΩ in series with each outer pin of the potentiometer, compute the valid range of ADC readings, and go to a new state `FAULT` outside it.
3. Add a speed limit that you can change over UART: send `5` for 50 %. Keep the interlock: a lower limit may take effect at once, a higher one only through the ramp.
4. Replace the busy loop with a timer interrupt every 10 ms (module 05) that runs `control_step()`. What has to become `volatile`, and why?
5. Measure the time from pressing B1 to STBY going low with a [logic analyzer](../../12-debugging/logic-analyzer.md). Is it 0.5 s plus at most 10 ms?

---

[⬆️ Projects](../README.md) | [🏠 Home](../../README.md)
