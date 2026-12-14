# Resistors & LEDs

An LED and a resistor form the first circuit of almost every embedded project. This lesson shows you how to choose the resistor, so that the LED is bright enough and neither the LED nor the microcontroller is overloaded. You will build the circuit in [Breadboards & Wiring](breadboards.md).

## Topics Covered

- Resistor values and color codes
- LED polarity and forward voltage
- Calculating a current-limiting resistor
- Current limits of a GPIO pin

## In Simple Terms

An LED is a **greedy drinker**: once it starts drinking, it takes as much as you let it and can harm itself. The **resistor** is a narrow straw that limits how fast it can drink. An LED is also a **one-way door**: turned around, it lets nothing through.

**Example:** for a red LED that drops about 2 V on a 3.3 V pin, a 330 Ω resistor limits the current to roughly 4 mA.

---

## Reading a Resistor

Small resistors carry their value as colored bands. The common type with **four bands** works like this:

| Band | Meaning |
|------|---------|
| 1 | First digit |
| 2 | Second digit |
| 3 | Multiplier (number of zeros) |
| 4 | Tolerance (gold = ±5 %) |

| Color | Digit | Color | Digit |
|-------|-------|-------|-------|
| Black | 0 | Green | 5 |
| Brown | 1 | Blue | 6 |
| Red | 2 | Violet | 7 |
| Orange | 3 | Gray | 8 |
| Yellow | 4 | White | 9 |

The values you will need most often:

| Value | Bands | Reading |
|-------|-------|---------|
| 330 Ω | orange, orange, brown, gold | 3, 3, one zero |
| 4.7 kΩ | yellow, violet, red, gold | 4, 7, two zeros |
| 10 kΩ | brown, black, orange, gold | 1, 0, three zeros |

Resistors with **five bands** have three digits before the multiplier, so 330 Ω becomes orange, orange, black, black.

> 💡 Red, orange, and brown can look alike in poor light. If you have a multimeter, measure the resistor before you use it.

A resistor has no direction. You can connect it either way round.

---

## How an LED Behaves

LED stands for *light-emitting diode*. Two things make it different from a resistor.

### It has a direction

| Leg | Name | Connect to | How to recognize it |
|-----|------|------------|---------------------|
| + | **Anode** | Towards the supply | Longer leg |
| − | **Cathode** | Towards GND | Shorter leg, flat edge on the case |

Connected the wrong way round at 3.3 V, a normal LED simply stays dark. Turn it around and it works.

### It doesn't follow Ohm's law

Below a certain voltage, an LED lets almost no current through. Around its **forward voltage** (V<sub>F</sub>), the current rises very steeply. A slightly higher voltage means a lot more current.

| LED color | Typical forward voltage |
|-----------|-------------------------|
| Red | about 1.8 to 2.2 V |
| Yellow | about 2.0 to 2.2 V |
| Green | about 2.0 to 3.2 V, depending on the type |
| Blue, white | about 2.8 to 3.4 V |

These are typical values. The LED's own datasheet has the exact ones.

> ⚠️ Never connect an LED directly between a supply or GPIO pin and GND. Without a resistor, almost nothing limits the current.

---

## Calculating the Resistor

The LED takes its forward voltage, and the resistor gets the rest:

```text
3.3 V ---[ R ]---(LED)--- GND
         1.3 V    2.0 V
```

Apply Ohm's law to the resistor alone:

```text
R = (V supply - V forward) / I
```

**Example: a red LED at 3.3 V with about 4 mA**

```text
R = (3.3 V - 2.0 V) / 0.004 A = 325 Ω   ->  choose 330 Ω
```

Resistors are sold in standard values, so 325 Ω isn't available in a normal kit. Pick the **next larger** standard value: a little less current is always safe.

Checking the choice:

```text
I = (3.3 V - 2.0 V) / 330 Ω = 3.9 mA
```

### How much current does an LED need?

Less than most people think. Many small LEDs are rated for up to 20 mA, but modern ones are clearly visible at 2 to 5 mA. Less current also means less load on the microcontroller.

| Resistor | Current (red LED, 3.3 V) |
|----------|--------------------------|
| 220 Ω | 5.9 mA |
| 330 Ω | 3.9 mA |
| 1 kΩ | 1.3 mA |

### Blue and white LEDs at 3.3 V

Their forward voltage is close to 3.3 V, so hardly anything is left for the resistor. They may be dim or stay dark. For your first circuits, use red or yellow LEDs.

---

## Current Limits of a GPIO Pin

When a pin drives an LED, the current comes out of the microcontroller. These limits are from the STM32F446RE datasheet (DS10693 Rev 11):

| Limit | Value | Where to find it |
|-------|-------|------------------|
| Normal use, with guaranteed output voltage | ±8 mA per pin | Table 57 |
| Higher current, with less exact output voltage | ±20 mA per pin | Table 57 |
| Pins PC13, PC14, and PC15 | ±3 mA per pin | Section 6.3.17 |
| **Absolute maximum** for one pin | ±25 mA | Table 14 |
| **Absolute maximum** for all pins together | ±120 mA | Table 14 |

The plus and minus signs stand for the two directions: the pin can **source** current (push it out) or **sink** it (take it in).

With 330 Ω, the LED uses about 4 mA, half of the normal limit. That leaves a comfortable margin.

> ⚠️ Absolute maximum ratings are damage limits, not design targets. Plan for 8 mA or less per pin.

### What if you need more?

Motors, relays, and LED strips need far more current than a pin can deliver. The pin then only gives the order, and a transistor or a driver chip switches the real current. You will do this in [Motors](../08-sensors-and-actuators/motors.md).

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The LED stays dark | It is connected the wrong way round, or the circuit isn't closed |
| The LED flashed once and never lit again | There was no resistor, and the LED is destroyed |
| The LED is very dim | The resistor is too large (e.g. 33 kΩ instead of 330 Ω): check the third band |
| A blue LED stays dark where a red one works | Its forward voltage is too high for 3.3 V |
| Several LEDs in parallel on one resistor have different brightness | The LED with the lowest forward voltage takes most of the current. Give each LED its own resistor |

---

## Try It Yourself

1. Which value has a resistor with the bands brown, black, red, gold? What about red, red, brown, gold?
2. Calculate the resistor for a yellow LED (2.1 V) at 3.3 V and 3 mA. Which standard value do you choose from 330 Ω, 390 Ω, and 470 Ω?
3. How much current flows if you use the same red LED and 330 Ω resistor at 5 V?
4. You connect ten red LEDs to ten pins, each with its own 330 Ω resistor. Is the total current within the limit?
5. The LED on your board is too bright at night. Would you use a larger or a smaller resistor?

---

⬅️ [Previous: Voltage, Current & Resistance](voltage-current-resistance.md) | [⬆️ Electronics Basics](README.md) | [Next: Pull-Up & Pull-Down Resistors](pull-up-and-pull-down.md) ➡️
