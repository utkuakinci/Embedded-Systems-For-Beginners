# GPIO Input

> 🚧 **Status:** Draft — content coming soon.

Read a button or any other digital signal.

## Topics Covered

- Input mode and the input data register
- Using the internal pull resistors
- Reading the user button (PC13)
- Polling

## In Simple Terms

An input pin is a **window your program looks through**. It shows only one of two pictures: high or low. **Polling** means walking to the window again and again, and you only see what is there at the moment you look.

**Example:** the loop looks at the button, sees "pressed", and turns on the LED. If the loop is busy elsewhere during a quick press, it misses it.

---

⬅️ [Previous: GPIO Output](gpio-output.md) | [⬆️ GPIO & Interrupts](README.md) | [Next: Debouncing](debouncing.md) ➡️
