# Watchdog

> 🚧 **Status:** Draft — content coming soon.

Restart automatically when your program hangs.

## Topics Covered

- Why programs hang
- The independent watchdog (IWDG)
- The window watchdog (WWDG)
- Where to refresh the watchdog, and where not to
- Detecting the cause of a reset

## In Simple Terms

A watchdog is a **guard who expects a regular "I'm fine" call**. As long as you call in time, nothing happens. If you go silent, the guard doesn't ask why: they reset everything and start again. The guard only knows that you called, not that your work is correct.

**Example:** you add an endless loop on purpose. The "I'm fine" calls stop, and shortly afterwards the board resets and the program starts again.

---

⬅️ [Previous: Input Capture](input-capture.md) | [⬆️ Timers & PWM](README.md)
