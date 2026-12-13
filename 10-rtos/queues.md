# Queues

> 🚧 **Status:** Draft — content coming soon.

Hand data safely from one task to another.

## Topics Covered

- Creating a queue
- Sending and receiving
- Blocking and timeouts
- Sending from an interrupt

## In Simple Terms

A queue is the **rail of order tickets** between the waiter and the cook. The waiter hangs up tickets, and the cook takes them down in the same order. If the rail is empty, the cook can wait for a ticket; if it is full, the waiter can wait for a free spot. Neither has to be there at the same moment.

**Example:** the sensor task hangs up a temperature every second, and the display task takes it down and shows it.

---

⬅️ [Previous: Tasks](tasks.md) | [⬆️ FreeRTOS](README.md) | [Next: Semaphores](semaphores.md) ➡️
