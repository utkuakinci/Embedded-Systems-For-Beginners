# Voltage, Current & Resistance

Three quantities describe what happens in almost every circuit in this guide, and one short formula connects them. With it, you can predict whether a part will work, stay cool, or burn out, before you connect anything.

## Topics Covered

- Voltage, current, and resistance
- Ohm's law
- Resistors in series and voltage dividers
- Power
- Ground and common reference
- Measuring with a multimeter

## In Simple Terms

Electricity is like **water in a pipe**. **Voltage** is the water pressure, **current** is how much water flows, and **resistance** is how narrow the pipe is. More pressure means more flow; a narrower pipe means less.

**Example:** with 3.3 V across a 330 Ω resistor, Ohm's law gives a current of 10 mA.

---

## The Three Quantities

| Quantity | Symbol | Unit | Water picture |
|----------|--------|------|---------------|
| Voltage | V | volt (V) | Pressure difference between two points |
| Current | I | ampere (A) | Amount of water flowing past a point |
| Resistance | R | ohm (Ω) | How narrow the pipe is |

Two details are easy to miss:

- **Voltage is always measured between two points.** "This pin has 3.3 V" really means "3.3 V more than ground".
- **Current needs a closed loop.** It flows from the supply, through your parts, and back to the supply. Break the loop anywhere, and everything stops.

```mermaid
flowchart LR
    P["3.3 V"] --> R["Resistor"] --> G["GND"]
    G -. "back through the supply" .-> P
```

### Units you will see

| Prefix | Factor | Example |
|--------|--------|---------|
| k (kilo) | × 1000 | 10 kΩ = 10 000 Ω |
| m (milli) | ÷ 1000 | 10 mA = 0.01 A |
| µ (micro) | ÷ 1 000 000 | 80 µA = 0.00008 A |

---

## Ohm's Law

```text
V = I × R        I = V / R        R = V / I
```

If you know two of the values, you can calculate the third.

**How much current flows through a 330 Ω resistor at 3.3 V?**

```text
I = V / R = 3.3 V / 330 Ω = 0.01 A = 10 mA
```

**Which resistor limits the current to 1 mA at 3.3 V?**

```text
R = V / I = 3.3 V / 0.001 A = 3300 Ω = 3.3 kΩ
```

> 💡 Shortcut: volts divided by **kilo**-ohms gives **milli**-amperes. 3.3 V / 0.33 kΩ = 10 mA.

### What a short circuit is

A plain wire has almost no resistance. Connect 3.3 V directly to GND, and Ohm's law asks for a huge current. The supply can't deliver that much: its voltage collapses, a protection circuit switches off, or something gets hot.

> ⚠️ Never connect a supply pin (3.3 V or 5 V) directly to GND.

---

## Resistors in Series: the Voltage Divider

Resistors connected one after another are **in series**. Their values add up, and the same current flows through both:

```text
3.3 V ---[ R1 = 10 kΩ ]---+---[ R2 = 10 kΩ ]--- GND
                          |
                        Vout

R total = 10 kΩ + 10 kΩ = 20 kΩ
I       = 3.3 V / 20 kΩ = 0.165 mA
Vout    = I × R2        = 1.65 V
```

The voltage is shared between the two resistors. This circuit is called a **voltage divider**:

```text
Vout = Vin × R2 / (R1 + R2)
```

A **potentiometer** is a voltage divider that you adjust by hand: turning the knob makes R1 larger and R2 smaller, or the other way round. You will read its output voltage in the [ADC lesson](../06-analog/adc.md).

> ⚠️ A voltage divider is for signals, not for power. Connect a motor or another hungry part to Vout, and the voltage drops, because the extra current also has to pass through R1.

---

## Power

Power tells you how much energy a part uses every second. In a resistor, all of it turns into heat:

```text
P = V × I        (watt, W)
```

| Case | Current | Power | Result |
|------|---------|-------|--------|
| 330 Ω at 3.3 V | 10 mA | 0.033 W | Stays cool |
| 10 Ω at 5 V | 500 mA | 2.5 W | Far too much for a small resistor |

The small resistors in most starter kits are rated for 0.25 W. The second one would become hot enough to burn you.

---

## Ground and Common Reference

**Ground (GND)** is the point we agree to call 0 V. All other voltages in the circuit are measured against it.

If two devices exchange signals, they must agree on what 0 V means. Otherwise, "3.3 V" from one device has no clear meaning for the other. In practice:

> **Devices that share a signal must also share ground.**

A missing ground wire between two boards or modules is one of the most common reasons why communication fails or behaves randomly.

---

## Measuring with a Multimeter

A simple, inexpensive multimeter is enough for this guide.

| You want to know | How to connect | Power |
|------------------|----------------|-------|
| **Voltage** (V⎓) | In parallel: touch the two points with the probes | On |
| **Resistance** (Ω) | Across the part, with the part removed from the circuit | **Off** |
| **Continuity** (beep) | Touch both ends of a wire or connection | **Off** |
| **Current** (mA) | In series: open the circuit and let the current flow through the meter | On |

To measure a voltage against ground, put the black probe on GND and the red probe on the point you are interested in.

> ⚠️ In current mode, the meter behaves almost like a plain wire. Touching 3.3 V and GND with it is a short circuit. After measuring current, put the red lead back into the **V/Ω** socket straight away.

Most of the time you don't need current mode at all. Measure the **voltage across a resistor** and use Ohm's law: 1.3 V across 330 Ω means about 4 mA.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The calculated current is 1000 times too large or too small | mA and A, or kΩ and Ω, were mixed up |
| The meter shows 0 V everywhere | The black probe isn't on the circuit's GND, or the circuit has no power |
| A resistance value makes no sense | The part was measured inside the circuit, or with the power on |
| The meter no longer measures current | Its internal fuse has blown, often after using current mode like voltage mode |
| Two modules exchange garbage | They don't share a common ground |

---

## Try It Yourself

1. How much current flows through a 1 kΩ resistor at 5 V? How much power does it use?
2. You want at most 2 mA from a 3.3 V supply. What is the smallest resistor you may use?
3. A voltage divider has R1 = 10 kΩ, R2 = 20 kΩ, and an input of 3.3 V. Calculate Vout.
4. Use Ohm's law to explain why the voltage divider gives 3.3 V when R1 is 0 Ω.
5. If you have a multimeter, measure the voltage of an AA battery. Then swap the probes. What changes?

---

[⬆️ Electronics Basics](README.md) | [Next: Resistors & LEDs](resistors-and-leds.md) ➡️
