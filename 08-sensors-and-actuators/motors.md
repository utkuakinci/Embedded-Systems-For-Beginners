# Motors

> 🚧 **Status:** Draft — content coming soon.

Make things move without damaging the board.

## Topics Covered

- DC, servo, and stepper motors
- Why a GPIO pin can't drive a motor
- Motor drivers and H-bridges
- Separate supplies, common ground, and flyback diodes
- Speed control with PWM

## In Simple Terms

A GPIO pin driving a motor is like **a child trying to push a truck**. The pin is good at giving orders, not at heavy work. A **motor driver** is the truck's engine: it receives a light signal ("forward, half speed") and delivers the real power, which comes from a separate supply.

**Example:** the pin sends a 50 % PWM signal to the driver, and the driver switches the motor's supply on and off at the same rhythm.

---

⬅️ [Previous: Sensors](sensors.md) | [⬆️ Sensors & Actuators](README.md) | [Next: Displays](displays.md) ➡️
