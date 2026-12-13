# Tasks

> 🚧 **Status:** Draft — content coming soon.

Split a program into independent jobs with priorities.

## Topics Covered

- Creating a task
- Task states
- Priorities and preemption
- `vTaskDelay` and periodic tasks
- Stack size

## In Simple Terms

A task is **one dish with its own recipe and its own tray** (its **stack**) that keeps everything in place while the cook is away. The **priority** says which dish goes first. A task that is **blocked** is in the oven: it needs no attention until the timer rings, so the cook is free for others.

**Example:** the LED task calls `vTaskDelay(pdMS_TO_TICKS(500))` and goes into the oven for 500 ms. Meanwhile, the sensor task gets the cook.

---

⬅️ [Previous: What Is an RTOS?](rtos-basics.md) | [⬆️ FreeRTOS](README.md) | [Next: Queues](queues.md) ➡️
