# Debouncing

> 🚧 **Status:** Draft — content coming soon.

Make one button press count as exactly one press.

## Topics Covered

- Why contacts bounce
- Seeing bounce in a counter
- Debouncing in software
- Debouncing with a capacitor

## In Simple Terms

A button press is like a **ball dropped on the floor**: it bounces a few times before it lies still. The microcontroller is fast enough to see every bounce. **Debouncing** means waiting until the ball is at rest before you say "it has landed".

**Example:** you press the button once and the counter may jump by 4. Once your code waits for the level to stay stable for 20 ms, it goes up by 1.

---

⬅️ [Previous: GPIO Input](gpio-input.md) | [⬆️ GPIO & Interrupts](README.md) | [Next: Interrupts](interrupts.md) ➡️
