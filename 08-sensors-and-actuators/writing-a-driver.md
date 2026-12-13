# Writing a Driver

> 🚧 **Status:** Draft — content coming soon.

Hide register details behind a few clear functions.

## Topics Covered

- Splitting a driver into `.h` and `.c` files
- Designing a small interface
- Reading the register map
- Error handling and timeouts
- Keeping the driver independent of the board

## In Simple Terms

A driver is a **waiter**. You order "the soup" and don't need to know which pot it's in or how hot the stove is. The **menu** (the header file) lists what you can order, and the kitchen can be rebuilt without changing the menu.

**Example:** `main.c` calls `temp_sensor_read(&temperature)`. Swap the sensor for another model, and only the driver changes.

---

⬅️ [Previous: Displays](displays.md) | [⬆️ Sensors & Actuators](README.md)
