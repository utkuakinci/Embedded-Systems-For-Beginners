# GPIO Output

> 🚧 **Status:** Draft — content coming soon.

Switch things on and off with a pin.

## Topics Covered

- Pin modes
- Push-pull and open-drain
- Driving an external LED
- Current limits and 3.3 V levels

## In Simple Terms

An output pin is a **light switch that your program flips**. **Push-pull** actively pushes the line up and pulls it down. **Open-drain** can only pull it down and relies on a spring (a pull-up resistor) to bring it back up.

**Example:** your code flips the switch twice per second, and the LED on the breadboard blinks.

---

[⬆️ GPIO & Interrupts](README.md) | [Next: GPIO Input](gpio-input.md) ➡️
