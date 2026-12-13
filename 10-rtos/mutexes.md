# Mutexes

> 🚧 **Status:** Draft — content coming soon.

Stop two tasks from using the same thing at once.

## Topics Covered

- Race conditions
- Locking and unlocking
- Priority inversion and priority inheritance
- Deadlocks

## In Simple Terms

A mutex is the **only key to the storeroom**. Whoever holds it can go in; everyone else waits, and the same person must bring it back. A **deadlock** is two people who each hold one key and wait forever for the other's.

**Example:** two tasks print to the same UART and their letters get mixed up. With a mutex, each one finishes its line before the other starts.

---

⬅️ [Previous: Semaphores](semaphores.md) | [⬆️ FreeRTOS](README.md)
