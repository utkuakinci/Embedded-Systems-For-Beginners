# Pull-Up & Pull-Down Resistors

A digital input should always read either 0 or 1. If nothing is connected to it, it does neither reliably. This lesson shows how a single resistor fixes that, and why a pressed button often reads as 0.

## Topics Covered

- Logic levels
- Floating inputs
- Pull-up and pull-down resistors
- Active-high and active-low signals
- Internal and external pull resistors

## In Simple Terms

A floating input is a **door without a spring**: the slightest breeze swings it open or closed. A **pull resistor** is a weak spring that holds the door in one position. A push from your hand (the button) easily beats the spring, and when you let go, the door returns.

**Example:** the blue button on the Nucleo board reads high when released and low when pressed, because a pull-up resistor holds the line high.

---

## When Is a Voltage a 0 or a 1?

A digital input sorts every voltage into one of two groups. For most pins of an STM32F446RE running at 3.3 V, the datasheet (DS10693 Rev 11, Table 56) gives these limits:

| Voltage at the pin | Reads as |
|--------------------|----------|
| Below 0.3 × 3.3 V ≈ **1.0 V** | 0 (low), guaranteed |
| Above 0.7 × 3.3 V ≈ **2.3 V** | 1 (high), guaranteed |
| In between | Not defined: it may read as either |

A good circuit keeps the voltage out of the middle zone, except for the short moment when it changes.

---

## The Problem: a Floating Input

Connect a button between a pin and GND, with nothing else:

```text
Pin ----[ button ]---- GND
```

- **Pressed:** the pin is connected to GND, so it reads 0. Good.
- **Released:** the pin is connected to nothing. It **floats**.

An input draws almost no current, so tiny disturbances are enough to move its voltage: a nearby wire, mains hum, or your finger. The reading may be 0, 1, or jump between the two.

What makes this nasty is that a floating input sometimes **seems** to work, until you move a cable.

---

## The Solution: a Pull Resistor

### Pull-up

A resistor connects the pin to 3.3 V:

```text
3.3 V ---[ 10 kΩ ]---+--- Pin
                     |
                 [ button ]
                     |
                    GND
```

| Button | What happens | Pin reads |
|--------|--------------|-----------|
| Released | The resistor pulls the pin up to 3.3 V | 1 |
| Pressed | The button connects the pin directly to GND and beats the resistor | 0 |

While the button is pressed, a small current flows through the resistor:

```text
I = 3.3 V / 10 kΩ = 0.33 mA
```

### Pull-down

The same idea, the other way round:

```text
3.3 V ---[ button ]---+--- Pin
                      |
                  [ 10 kΩ ]
                      |
                     GND
```

| Button | Pin reads |
|--------|-----------|
| Released | 0 |
| Pressed | 1 |

### Why not just use a wire?

With a wire instead of the resistor, pressing the button would connect 3.3 V directly to GND: a short circuit. The resistor must be **weak enough** for the button to win, but **strong enough** to beat disturbances.

| Value | Effect |
|-------|--------|
| Too small (e.g. 100 Ω) | Wastes current: 33 mA while the button is pressed |
| **4.7 kΩ to 10 kΩ** | A good choice for most buttons and signals |
| Too large (e.g. 1 MΩ) | Too weak: disturbances get through, and signals change slowly |

---

## Active-High and Active-Low

A signal is **active-low** if it means "yes" when it is 0. A button with a pull-up is active-low: pressed = 0.

This feels backwards at first, but it is very common. In datasheets and schematics, active-low signals are marked in several ways:

| Notation | Example |
|----------|---------|
| A line above the name | R̅E̅S̅E̅T̅ |
| The letter `n` | `nRESET`, `RESETn`, `NRST` |
| A slash or `#` | `/CS`, `CS#` |

The reset pin of your STM32 is called **NRST**: pull it low, and the chip resets.

In code, hide the inversion in one place, so the rest of the program stays readable:

```c
/* Active-low: the pin reads 0 while the button is pressed */
bool button_is_pressed(void)
{
    return read_button_pin() == 0;
}
```

Here, `read_button_pin()` stands for the real read function, which you will learn in [GPIO Input](../04-gpio-and-interrupts/gpio-input.md).

---

## Internal and External Resistors

The STM32 has pull-up and pull-down resistors **inside** the chip. You switch them on in software for each pin, and you don't need any extra parts.

| | Internal | External |
|---|----------|----------|
| Parts needed | None | One resistor per signal |
| Value | About 40 kΩ (30 to 50 kΩ) on most pins | You choose |
| Active while the chip is in reset | Not on most pins | Yes |
| Good for | Buttons close to the board | Long wires, I2C, signals that must be safe at power-up |

The internal value comes from Table 56 of the datasheet. With 40 kΩ, only about 0.08 mA flows while the button is pressed.

**Rules of thumb:**

- A button on the breadboard: use the internal pull-up.
- The I2C bus: always use external resistors, often 4.7 kΩ. Many sensor modules already have them on board. See [I2C](../07-communication/i2c.md).
- The enable input of a motor driver: use an external resistor that keeps the motor **off** until your program has started.

> 💡 The blue user button on the Nucleo board already has its own pull-up resistor on the board.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The input changes when you touch the wire | The input is floating: there is no pull resistor |
| The button works "backwards" | It is active-low. Invert the value in code |
| The button always reads as pressed | The wrong pull direction is enabled, or the button is turned by 90° ([Breadboards](breadboards.md#your-second-circuit-add-a-button)) |
| The board switches off when you press the button | There is a short circuit: the resistor is missing or in the wrong place |
| I2C doesn't work at all | The pull-up resistors on SDA and SCL are missing |

---

## Try It Yourself

1. Draw a button with a pull-down resistor. What does the pin read when the button is pressed?
2. Calculate the current through a 4.7 kΩ pull-up at 3.3 V while the button is pressed.
3. A pin measures 1.6 V. What does the program read?
4. A door sensor closes its contact when the door is **closed** and connects the pin to GND. With a pull-up, what does the pin read when the door is open? What does it read if someone cuts the wire? Why is that useful for an alarm system?
5. Look at the list of active-low notations above. Find at least one active-low signal in the datasheet of any part you own.

---

⬅️ [Previous: Resistors & LEDs](resistors-and-leds.md) | [⬆️ Electronics Basics](README.md) | [Next: Breadboards & Wiring](breadboards.md) ➡️
