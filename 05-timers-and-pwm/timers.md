# Timers

> 🚧 **Status:** Draft — content coming soon.

Do something at exact intervals without blocking the CPU.

## Topics Covered

- Counter, prescaler, and auto-reload value
- Calculating a timer period
- Timer interrupts
- SysTick and `HAL_Delay`

## In Simple Terms

A hardware timer is a **kitchen timer**. Waiting in a delay loop is staring at the clock and doing nothing else. With a kitchen timer, you set it, carry on cooking, and it rings when the time is up. The **prescaler** sets how fast it ticks, and the **auto-reload value** sets how far it counts before it rings.

**Example:** a timer rings every 500 ms and toggles the LED, while the main loop stays free to read the button.

---

[⬆️ Timers & PWM](README.md) | [Next: PWM](pwm.md) ➡️
