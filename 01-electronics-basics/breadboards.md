# Breadboards & Wiring

A breadboard lets you build a circuit in minutes and change it just as quickly, without soldering. In this lesson you build your first two circuits. The Nucleo board only serves as a power supply here, so you don't have to write any code yet.

## Topics Covered

- How breadboard rows and rails are connected
- Powering a breadboard from the Nucleo board
- Wire colors and tidy wiring
- Checking for shorts before powering on
- Your first two circuits: an LED, and an LED with a button

## In Simple Terms

A breadboard is a **set of hidden power strips**. All the holes in one short row are secretly the same socket, so two wires plugged into that row are connected. The long **rails** on the sides are the main supply that everyone shares.

**Example:** plug both legs of an LED into the same row and it never lights up: you have connected its two ends to each other.

---

## Hardware Needed

- Nucleo-F446RE and a USB cable **that supports data**, connected to a computer
- Breadboard and jumper wires (male-to-male)
- 1 red LED
- 1 resistor, 330 Ω (orange, orange, brown)
- 1 push button with four legs
- Optional: a multimeter

> ⚠️ A USB phone charger doesn't work with the board's default settings. The STM32 only gets power after the computer has agreed to supply it, and a charger can't do that.

---

## How a Breadboard Is Connected

```text
        rails          a b c d e     f g h i j          rails
        + -                                             + -
   1    o o            o-o-o-o-o     o-o-o-o-o          o o
        | |                                             | |
   2    o o            o-o-o-o-o     o-o-o-o-o          o o
        | |                                             | |
   3    o o            o-o-o-o-o     o-o-o-o-o          o o
        | |                                             | |
                                  ^
                           gap in the middle
```

- **Rows:** the five holes `a` to `e` in one row are connected. So are `f` to `j`.
- **Gap:** the gap separates the two halves. `e` and `f` are **not** connected.
- **Rails:** the long lines run along the board. Use them for 3.3 V (+) and GND (−).

> ⚠️ On some breadboards, the rails are interrupted in the middle. Look for a break in the printed red and blue lines, or check with the multimeter's beep mode.

The gap is exactly wide enough for a chip to sit across it, so that each of its pins gets its own row.

---

## Power from the Nucleo Board

The power pins are on the connector labeled **CN6**, on the left side of the board:

| Label on the board | Connector pin | Connect to |
|--------------------|---------------|------------|
| `3V3` | CN6 pin 4 | Red (+) rail |
| `GND` | CN6 pin 6 or 7 | Blue (−) rail |

Use **3V3**, not `5V`, for the circuits in this guide, unless a lesson says otherwise. The STM32 works at 3.3 V, and not all of its pins tolerate 5 V.

### How much can it deliver?

When the board is powered by USB, the board and everything connected to it may use at most **300 mA** together (UM1724 Rev 17, section 7.5.1). That is plenty for LEDs and sensors, but not for motors.

---

## Wiring Habits That Save Time

| Wire color | Use for |
|------------|---------|
| Red | 3.3 V |
| Black (or blue) | GND |
| Other colors | Signals, one color per signal |

The colors make no electrical difference. They only help you see mistakes.

- **Change wires only with the USB cable unplugged.**
- Keep wires short and flat, so you can see the circuit underneath.
- Build in small steps and test after each one.

### Before you plug in: the 30-second check

1. Follow every wire with your finger and compare it with the wiring table.
2. Check that no bare legs touch each other.
3. With the USB cable unplugged, set the multimeter to beep mode and touch the + and − rails. It must **not** beep continuously. If it does, you have a short circuit: find it before you connect the power.

---

## Your First Circuit: an LED

### Wiring

| From | To |
|------|----|
| Nucleo `3V3` | + rail |
| Nucleo `GND` | − rail |
| + rail | Row 5, hole `a` |
| 330 Ω resistor, first leg | Row 5, hole `c` |
| 330 Ω resistor, second leg | Row 10, hole `c` |
| LED, long leg (anode) | Row 10, hole `e` |
| LED, short leg (cathode) | Row 11, hole `e` |
| Row 11, hole `a` | − rail |

Follow the path of the current:

```mermaid
flowchart LR
    V["3V3"] --> A["Row 5"] --> R["330 Ω"] --> B["Row 10"] --> L["LED"] --> C["Row 11"] --> G["GND"]
```

Do the 30-second check, then plug in the USB cable.

**Expected result:** the red power LED (LD3) on the Nucleo board and your LED on the breadboard both light up.

If you have a multimeter, measure the voltage across the resistor. You should see roughly 1.3 V, which means a current of about 4 mA. Your value will differ a little, because every LED is slightly different.

---

## Your Second Circuit: Add a Button

A small push button has four legs, but only **two** contacts. The legs are connected in pairs, all the time. Pressing the button connects the two pairs:

```text
   1 ------ 1      These two legs are always connected
       |
     button
       |
   2 ------ 2      These two legs are always connected
```

Place the button **across the gap** in the middle of the breadboard, so that its legs sit in two different rows on each side.

> 💡 Can't tell which legs belong together? Use **diagonally opposite** legs. They always belong to different contacts.

### Wiring

Unplug the USB cable. Place the button across the gap with its legs in row 20 (`e` and `f`) and row 22 (`e` and `f`). Then change **one** connection of the first circuit:

| From | To | |
|------|----|-|
| + rail | Row 5, hole `a` | Remove this wire |
| + rail | Row 20, hole `a` | New |
| Row 22, hole `j` | Row 5, hole `a` | New |

Holes `20a` and `22j` lead to diagonally opposite legs of the button.

**Expected result:** the LED lights up only while you hold the button.

This button switches the LED's current directly, without any program. In [GPIO Input](../04-gpio-and-interrupts/gpio-input.md), the microcontroller will read the button and decide for itself what to do.

---

## Finding a Mistake

When a circuit doesn't work, measure voltages against GND, step by step along the path of the current:

| Measure at | Expected (LED on) | If it is different |
|------------|-------------------|--------------------|
| + rail | 3.3 V | No power: check the USB cable and the `3V3` wire |
| Row 5 | 3.3 V | The wire from the rail is loose, or the button is open |
| Row 10 | About 2 V | 3.3 V: the LED is the wrong way round or not connected. 0 V: the resistor isn't connected |
| Row 11 | 0 V | The wire to the − rail is missing |

The fault lies between the last correct value and the first wrong one. This method works for every circuit, however large.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| Nothing works, and LD3 is off | A short circuit, a charger instead of a computer, or a faulty USB cable |
| The LED never lights up | It is the wrong way round, or both legs are in the same row |
| Only half of the breadboard has power | The rails are interrupted in the middle |
| The LED is on all the time, even without pressing | The button is turned by 90°, so you are using two legs that are always connected |
| The circuit works only when you press on it | A loose wire or a worn-out contact. Use different holes |

---

## Try It Yourself

1. Turn the LED around. What happens? Turn it back.
2. Add a second LED with its own 330 Ω resistor, so that both light up at the same time.
3. Replace the 330 Ω resistor with a 1 kΩ one. Predict the current first, then compare the brightness.
4. Rebuild the second circuit so that the LED is **on** when the button is released and **off** when it is pressed. Hint: put the button parallel to the LED. What current flows while the button is pressed, and why isn't it a short circuit?
5. Ask someone to secretly change one wire in your circuit. Find the mistake by measuring instead of looking.

---

⬅️ [Previous: Pull-Up & Pull-Down Resistors](pull-up-and-pull-down.md) | [⬆️ Electronics Basics](README.md) | [Next: Reading Datasheets](reading-datasheets.md) ➡️
