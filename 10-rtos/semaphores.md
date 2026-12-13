# Semaphores

> 🚧 **Status:** Draft — content coming soon.

Signal between tasks and interrupts.

## Topics Covered

- Binary semaphores
- Counting semaphores
- Waking a task from an interrupt
- Task notifications as a lighter alternative

## In Simple Terms

A **binary semaphore** is the **bell on the kitchen counter**. It carries no details, only "something is ready", and whoever is waiting for it wakes up. A **counting semaphore** is the display at a parking garage: it shows how many spaces are free, and at zero you wait.

**Example:** the button interrupt rings the bell and returns at once. The button task wakes up and does the longer work.

---

⬅️ [Previous: Queues](queues.md) | [⬆️ FreeRTOS](README.md) | [Next: Mutexes](mutexes.md) ➡️
