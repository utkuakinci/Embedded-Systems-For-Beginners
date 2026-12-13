# Interrupts

> 🚧 **Status:** Draft — content coming soon.

Let the hardware call your code the moment something happens.

## Topics Covered

- Polling and interrupts
- EXTI and the NVIC
- Writing an interrupt handler
- Priorities
- Sharing data with the main loop (`volatile`)

## In Simple Terms

An interrupt is a **doorbell**. Without one, you would have to walk to the door every minute to check whether someone is there (**polling**). With a doorbell, you get on with your work, and when it rings you pause, answer the door, and continue where you left off. Keep the visit short: while you chat at the door, your work is waiting.

**Example:** the main loop keeps blinking an LED. Pressing the button "rings the bell": the interrupt handler runs briefly, and then the blinking continues.

---

⬅️ [Previous: Debouncing](debouncing.md) | [⬆️ GPIO & Interrupts](README.md)
