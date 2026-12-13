# What Is an RTOS?

> 🚧 **Status:** Draft — content coming soon.

Why a single loop stops being enough, and what an RTOS adds.

## Topics Covered

- The super loop and its limits
- The scheduler and the tick
- What "real-time" means
- Adding FreeRTOS to a project

## In Simple Terms

A microcontroller with one core is **one cook with several dishes**. In a **super loop**, the cook works on the dishes in a fixed order, even if something is burning. An **RTOS** is the kitchen manager who says "leave the salad, stir the sauce now". There is still only one cook; the manager just switches them quickly and at the right moments.

**Example:** the LED blinks, the sensor is read, and text is printed, each written as its own simple loop, and they all appear to run at once.

---

[⬆️ FreeRTOS](README.md) | [Next: Tasks](tasks.md) ➡️
