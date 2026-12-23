# Motors

Blinking an LED is safe: it draws a few milliamps. A motor draws hundreds of milliamps, sometimes amps, it sends voltage spikes back into the circuit when it switches off, and it disturbs everything on the same supply. This lesson explains why a motor never connects to a pin directly, how a motor driver works, and controls a DC motor and a servo.

## Topics Covered

- DC, servo, and stepper motors
- Why a GPIO pin can't drive a motor
- Motor drivers and H-bridges
- Separate supplies, common ground, and flyback diodes
- Speed control with PWM

## In Simple Terms

A GPIO pin driving a motor is like **a child trying to push a truck**. The pin is good at giving orders, not at heavy work. A **motor driver** is the truck's engine: it receives a light signal ("forward, half speed") and delivers the real power, which comes from a separate supply.

**Example:** the pin sends a 50 % PWM signal to the driver, and the driver switches the motor's supply on and off at the same rhythm.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | |
| Small DC motor | A hobby motor for 3 V to 6 V, like those in toy cars |
| TB6612FNG motor driver board | Drives two DC motors, works with 3.3 V logic |
| Hobby servo | For example a small 9 g servo |
| Separate supply for the motors | 4 AA batteries (about 6 V) or a 5 V adapter |
| Potentiometer, 1 kΩ to 10 kΩ | Sets the speed or the angle |

## Wiring

Each example's README has its wiring table: [DC motor](../examples/08-dc-motor/README.md#wiring), [servo](../examples/08-servo/README.md#wiring). The rules in [Power: Separate Supplies, Common Ground](#power-separate-supplies-common-ground) apply to both.

---

## Kinds of Motors

| Motor | What it does | Controlled by | Typical use |
|-------|--------------|---------------|-------------|
| **DC motor** (brushed) | Spins as long as it has power. Voltage sets the speed, polarity sets the direction | PWM through an H-bridge | Wheels, fans, pumps |
| **Servo** | Turns to an angle and holds it | A 50 Hz pulse, its width is the angle | Steering, robot joints, flaps |
| **Stepper** | Turns in exact steps, often 200 per turn | A step pulse and a direction signal to a stepper driver | 3D printers, CNC machines, camera sliders |
| **Brushless DC** (BLDC) | Like a DC motor, but more efficient and durable | A dedicated controller (ESC) | Drones, e-bikes, hard drives |

---

## Why a Pin Can't Drive a Motor

Three reasons, each enough on its own:

1. **Current.** A pin delivers 8 mA in normal use and must never exceed 25 mA ([GPIO Output](../04-gpio-and-interrupts/gpio-output.md#current-limits-and-33-v-levels)). A small hobby motor takes 100 to 300 mA while running, and several times more while starting or when it is blocked: the **stall current**.
2. **Voltage spikes.** A motor's coil stores energy in its magnetic field. When the current is switched off, the coil tries to keep it flowing and produces a voltage spike that can be many times the supply voltage. It destroys a pin, and then often the chip.
3. **Noise.** The brushes of a DC motor spark, and its current changes quickly. On the same supply as the microcontroller, that causes resets and wrong ADC readings.

So the pin only gives the order. A **transistor** or a **motor driver chip** does the switching, powered from a separate supply.

---

## One Direction: a Transistor and a Flyback Diode

For a motor that only needs to turn one way, one N-channel MOSFET is enough. It works like a switch between the motor and GND, and the pin turns it on and off:

```text
   +6 V (motor supply)
     │
     ├────────┐
     │        │
   ( M )     ─┴─  flyback diode,
     │       ─▲─  pointing towards +6 V
     ├────────┘
     │
     │ drain
   ──┤ N-channel MOSFET (logic level)
 gate│
     │ source
     │
    GND  ←──── also connected to the Nucleo's GND

 Nucleo pin ──[100 Ω]── gate
```

The **flyback diode** sits across the motor. While the motor runs, it does nothing, because it is reversed. When the transistor switches off, the coil's current flows around through the diode instead of making a spike. Without it, the spike hits the transistor.

> 💡 The MOSFET must be a **logic-level** type: fully on at a gate voltage of 3.3 V. Its datasheet gives the on-resistance at V<sub>GS</sub> = 2.5 V or 3.3 V. Many popular MOSFETs only switch fully at 10 V.

---

## Two Directions: the H-Bridge

To reverse a DC motor, the current through it must reverse. An **H-bridge** does that with four switches, arranged like the letter H with the motor in the middle:

```text
           +VM                              +VM
      ┌─────┴─────┐                    ┌─────┴─────┐
     S1          S3                   S1          S3
   (closed)    (open)               (open)     (closed)
      │           │                    │           │
      ├──( M )────┤                    ├──( M )────┤
      │   ──→     │                    │    ←──    │
     S2          S4                   S2          S4
   (open)     (closed)             (closed)     (open)
      └─────┬─────┘                    └─────┬─────┘
           GND                              GND
        forward                          backward
```

| S1 | S2 | S3 | S4 | Result |
|----|----|----|----|--------|
| on | off | off | on | Current flows one way: forward |
| off | on | on | off | Current flows the other way: backward |
| off | on | off | on | Both motor wires at GND: **short brake** |
| off | off | off | off | Motor disconnected: it **coasts** to a stop |
| on | on | – | – | **Short circuit** from +VM to GND: never |

The last row is called **shoot-through**. A driver chip prevents it: it adds a short **dead time** while switching, so that the two switches on one side are never on together (TB6612FNG datasheet, "H-SW Operating Description").

Braking and coasting are different. In **short brake**, the motor works as a generator into a short circuit, and stops quickly. In **coast**, it rolls out slowly.

---

## The TB6612FNG Motor Driver

The TB6612FNG from Toshiba contains two H-bridges, the dead-time logic, and protection. Values from its datasheet:

| Feature | Value |
|---------|-------|
| Motor supply VM | 2.5 V to 13.5 V (operating range), 15 V absolute maximum |
| Logic supply VCC | 2.7 V to 5.5 V: works with the Nucleo's 3.3 V |
| Output current | 1.0 A per channel continuously (at VM ≥ 4.5 V), 3.2 A peak for short pulses |
| PWM frequency | Up to 100 kHz |
| Inputs | Each has a 200 kΩ pull-down inside: unconnected means low |
| Protection | Thermal shutdown and low-voltage detection. The output transistors have built-in diodes for the flyback current |

Each channel is controlled by three inputs, and the whole chip by STBY (datasheet, "H-SW Control Function"):

| IN1 | IN2 | PWM | STBY | OUT1 | OUT2 | Mode |
|-----|-----|-----|------|------|------|------|
| H | H | any | H | L | L | Short brake |
| L | H | H | H | L | H | CCW (backward) |
| L | H | L | H | L | L | Short brake |
| H | L | H | H | H | L | CW (forward) |
| H | L | L | H | L | L | Short brake |
| L | L | H | H | off | off | Stop: the motor coasts |
| any | any | any | L | off | off | Standby |

So IN1 and IN2 choose the direction, and the PWM input switches between "drive" and "brake" at the PWM frequency. The duty cycle sets the speed.

> ⚠️ The TB6612FNG is a small chip. Check the motor's **stall current**: if it exceeds the driver's limits, the driver gets hot and shuts down. For bigger motors, use a bigger driver.

---

## Speed Control with PWM

A motor can't follow a 20 kHz signal: its mass and coil smooth the pulses out. It reacts to the **average** voltage, just like an LED's brightness follows the average current in [PWM](../05-timers-and-pwm/pwm.md):

```text
average voltage = duty cycle × VM

  25 %  ─┐ ┌───┐ ┌───┐ ┌──      ≈ 1.5 V at VM = 6 V
         └─┘   └─┘   └─┘
  75 %  ───┐ ┌───┐ ┌───┐ ┌      ≈ 4.5 V
           └─┘   └─┘   └─┘
```

The PWM frequency matters:

| Frequency | Effect |
|-----------|--------|
| A few hundred Hz to a few kHz | The motor whines at that pitch. Fine for tests |
| About 20 kHz | Above what most people hear. A common choice |
| Far above that | The driver's switches lose more energy at every switching edge |

The [DC motor example](../examples/08-dc-motor/README.md) uses TIM3 at 20 kHz: 16 MHz / 800 = 20 kHz, so the duty cycle has 800 steps.

```c
/* forward at 50 % */
GPIOA_BSRR = (1U << (9U + 16U));           /* AIN2 = L */
GPIOA_BSRR = (1U << 8U);                   /* AIN1 = H */
TIM3_CCR1  = 400U;                         /* 400 of 800 */
```

A motor doesn't start at the smallest duty cycles: below a certain point, its torque can't overcome friction, and it only hums. That is why the example has a **dead zone** around the potentiometer's middle.

### Ramping

Switching a running motor from full speed forward to full speed backward makes it act as a generator against the supply for a moment. The current spike can reset the board or trip the driver's protection. The example changes the speed by at most 16 steps every 10 ms, so a full reversal takes about a second:

```c
if (speed < target)
{
    speed = ((target - speed) > RAMP_STEP) ? (speed + RAMP_STEP) : target;
}
```

### With the HAL

Set up TIM3 channel 1 as *PWM Generation CH1* with *Prescaler* 0 and *Counter Period* 799, and PA8 and PA9 as *GPIO_Output*:

```c
  /* USER CODE BEGIN 2 */
  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
  /* USER CODE END 2 */

  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_SET);     /* AIN1 = H */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_9, GPIO_PIN_RESET);   /* AIN2 = L: forward */
  __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 400);      /* 50 % */
```

---

## Servos

A hobby servo has its own motor driver inside, together with a small DC motor, a gearbox, and a potentiometer on the output shaft. The potentiometer tells the servo's electronics where the arm is. They compare that with the angle you ask for, and drive the motor until both match. This is a **closed control loop**:

```mermaid
flowchart LR
    S["Your pulse<br/>1–2 ms"] --> C["Servo electronics:<br/>compare"]
    C --> D["Motor driver<br/>+ DC motor"]
    D --> G["Gearbox<br/>+ arm"]
    G --> P["Potentiometer:<br/>where is the arm?"]
    P --> C
```

So you never drive the servo's motor yourself. You only send the pulse described in [PWM: Controlling a Servo](../05-timers-and-pwm/pwm.md#controlling-a-servo): every 20 ms, 1 ms for one end, 1.5 ms for the middle, 2 ms for the other end.

The [servo example](../examples/08-servo/README.md) reads a potentiometer on A0, smooths the reading with the exponential filter from [Filtering](../06-analog/filtering.md), and maps it to a pulse of 1000 to 2000 µs:

```c
pulse_us  = PULSE_MIN_US + (smoothed * (PULSE_MAX_US - PULSE_MIN_US)) / 4095U;
TIM3_CCR1 = pulse_us;                      /* the timer counts in microseconds */
```

Without the filter, the noise of the ADC makes the servo twitch: it reacts to every small change.

---

## Steppers in Short

A stepper motor has several coils and turns by a fixed angle each time the current pattern through them changes. A common type has **200 steps per turn**: 1.8° per step. It needs no position sensor for normal use: count the steps and you know the angle, as long as the motor never skips a step because the load is too heavy.

Steppers are almost always driven through a **stepper driver** board. Common boards take two signals:

| Signal | Meaning |
|--------|---------|
| **STEP** | Each pulse moves the motor one step (or a fraction of a step, in microstepping mode) |
| **DIR** | High or low: the direction |

The speed is the frequency of the STEP pulses, which a timer can generate, just like PWM. Steppers draw current even when standing still, to hold their position, so they get warm.

---

## Power: Separate Supplies, Common Ground

The most common cause of trouble with motors is the power wiring, not the code.

```text
 ┌───────────────┐   USB    ┌────────────┐
 │      PC       ├──────────┤  Nucleo    │
 └───────────────┘          │            │  PWM, IN1, IN2
                            │       GND  ├──────────┬───────────────┐
                            └────────────┘          │               │
                                                    │        ┌──────┴──────┐
  ┌──────────────┐  +6 V                            │        │ Motor driver│
  │ Motor supply ├──────────────────────────────────┼────────┤ VM          │
  │  (batteries) ├──────────────────────────────────┘        │ GND         ├──( M )
  └──────────────┘  GND                                      └─────────────┘
```

- **Separate supply:** the motor current comes from its own batteries or adapter, through the driver, never through the Nucleo.
- **Common ground:** the GND of the motor supply, the driver, and the Nucleo are connected. Without it, the control signals have no reference, and the driver sees random levels.
- **A capacitor** of 100 µF or more across VM and GND, close to the driver, covers the short current peaks. Many driver boards already have one.
- **Short, thick wires** for the motor current. Keep them away from the signal and sensor wires.

> ⚠️ If the board resets when the motor starts, the motor is disturbing the Nucleo's supply. Check the common ground, the separate supply, and the capacitor before you look for a bug in the code.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The board resets when the motor starts | The motor runs from the Nucleo's supply, or the motor supply is too weak |
| The motor doesn't turn, the driver is fine | STBY is low, or no common ground |
| The motor only hums at low duty cycles | Below a certain duty cycle, its torque can't overcome friction: add a dead zone |
| The motor whines | The PWM frequency is in the audible range: use about 20 kHz |
| The driver gets hot or switches off | The motor's current exceeds the driver's limits, often the stall current |
| The servo twitches or jitters | Noisy input value (filter it), or a weak supply |
| A pin or a transistor died after the motor was switched off | No flyback diode |

---

## Try It Yourself

1. Run the [DC motor example](../examples/08-dc-motor/README.md). Change `PWM_TOP` so that the PWM runs at 1 kHz (`16 000`). What do you hear? Change it back.
2. Find the smallest duty cycle at which your motor starts to turn, and the smallest at which it keeps turning once it runs. Why are they different? Adjust `DEAD_ZONE`.
3. Change the brake in the example to coasting (IN1 = IN2 = L) and compare how fast the motor stops.
4. Remove the filter from the [servo example](../examples/08-servo/README.md) (use `raw` directly) and watch the servo. Then try alpha = 1/32 instead of 1/8. What do you gain, and what do you lose?
5. Drive the second channel of the TB6612FNG (BIN1, BIN2, PWMB) from another timer channel, and make the two motors turn in opposite directions.

---

⬅️ [Previous: Sensors](sensors.md) | [⬆️ Sensors & Actuators](README.md) | [Next: Displays](displays.md) ➡️
