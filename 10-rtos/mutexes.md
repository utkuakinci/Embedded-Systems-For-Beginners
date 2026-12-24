# Mutexes

When two tasks use the same thing, a UART, an I2C bus, a shared variable, they can get in each other's way: one task is switched out in the middle of its work, and the other one changes things underneath it. A **mutex** (mutual exclusion) makes sure only one task at a time uses the shared resource. This lesson shows the problem, fixes it with a mutex, and explains two traps that come with locking: priority inversion and deadlock.

## Topics Covered

- Race conditions
- Locking and unlocking
- Priority inversion and priority inheritance
- Deadlocks

## In Simple Terms

A mutex is the **only key to the storeroom**. Whoever holds it can go in; everyone else waits, and the same person must bring it back. A **deadlock** is two people who each hold one key and wait forever for the other's.

**Example:** two tasks print to the same UART and their letters get mixed up. With a mutex, each one finishes its line before the other starts.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | B1 on the board, UART through the ST-LINK |

All code in this lesson comes from the [mutex example](../examples/10-mutex/README.md), unless noted otherwise.

---

## Race Conditions

A **race condition** is a bug whose effect depends on the exact timing of tasks: who happens to run when. The example has two tasks with the same priority, each printing a whole line every 20 ms:

```c
static void printer_task(void *parameter)
{
    const char *line = (const char *)parameter;   /* "AAAA...\r\n" or "bbbb...\r\n" */

    for (;;)
    {
        uart_puts(line);                 /* about 4 ms for 44 characters at 115200 baud */
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
```

A line takes about 4 ms to send, but FreeRTOS switches between tasks of the same priority every 1 ms tick. So the first task is switched out after a few characters, the second one starts its own line, and the output becomes:

```text
AAAAAAAAAAAAbbbbbbbbbbbbAAAAAAAAAAAAbbbbbbbbbbbb...
```

Hold B1 in the example to see it.

### Not just printing

The same happens with data. Even `counter++` isn't one step for the processor:

```text
task A: load counter (5) into a register
                                      ── switch ──
                                      task B: load counter (5)
                                      task B: add 1, store 6
                                      ── switch ──
task A: add 1 to its register (6), store 6

two increments, but counter only went from 5 to 6
```

Any **read-modify-write** of shared data, and any sequence of steps that must not be interrupted (a whole line, a whole I2C transfer, a struct with several fields), needs protection.

---

## Locking and Unlocking

```c
static SemaphoreHandle_t uart_mutex;

uart_mutex = xSemaphoreCreateMutex();    /* starts available */
configASSERT(uart_mutex != NULL);
```

```c
xSemaphoreTake(uart_mutex, portMAX_DELAY);   /* lock: wait until nobody else holds it */
uart_puts(line);                             /* only one task at a time gets here */
xSemaphoreGive(uart_mutex);                  /* unlock */
```

If task B tries to take the mutex while task A holds it, B is **blocked** until A gives it back. A can be switched out while it holds the mutex, but B can't get into the protected part. The lines stay whole:

```text
AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA
bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb
```

In the example, `waited_for_mutex` counts how often a task found the mutex taken and had to wait.

### Rules for mutexes

- **The task that takes it gives it back.** A mutex has an **owner**. That is the main difference from a binary semaphore, where anyone may give.
- **Hold it as briefly as possible.** Everything that waits for the mutex is stopped meanwhile. Prepare data before taking it, and finish the rest after giving it back.
- **Never in an interrupt.** An interrupt can't block, and can't own anything. Use a [semaphore or a queue](semaphores.md) to hand the work to a task.
- **Every path must give it back**, including early returns and errors. In C++, an [RAII guard](../09-embedded-cpp/raii.md) does this automatically.

### The gatekeeper alternative

Another way to share a resource: give it to **one task only**, and let the others send it requests through a queue. The [queue example](../examples/10-queue/README.md) works this way: only the printer task uses the UART, so it needs no mutex at all. This **gatekeeper task** pattern avoids locking entirely, at the cost of a queue and a task.

---

## Priority Inversion

Mutexes and priorities together can produce a strange situation. Three tasks:

```text
priority
  high   H  ..................wants the mutex → blocked ..............█████
  medium M  ..........██████████████████████████████████████..........
  low    L  ████ takes the mutex ███                         ████ gives it back
            ───────────────────────────────────────────────────────────────► time
```

1. **L** (low) takes the mutex.
2. **H** (high) becomes ready, preempts L, tries to take the mutex, and blocks: L holds it.
3. **M** (medium) becomes ready. It doesn't need the mutex at all, but its priority is higher than L's, so it runs, for as long as it likes.
4. L can't run, so it can't give the mutex back, so H waits, for M, a task with **lower** priority than H.

The high-priority task is effectively running at the lowest priority. This is **priority inversion**. A well-known case happened on NASA's Mars Pathfinder lander in 1997: a high-priority task kept missing its deadline in this way, and the watchdog kept resetting the system until engineers enabled priority inheritance by a software update.

### Priority inheritance

FreeRTOS mutexes (`configUSE_MUTEXES = 1`) use **priority inheritance**: while a higher-priority task waits for a mutex, the task holding it temporarily **inherits** the higher priority.

```text
priority
  high   H  ............wants the mutex → blocked ....█████████
  medium M  .........................................................████
  low    L  ████ takes ███ (runs at H's priority) ████ gives back
            ───────────────────────────────────────────────────────────────► time
```

Now M can't preempt L. L finishes quickly, gives the mutex back, drops to its own priority, and H runs. This only works with a **mutex**, not with a binary semaphore: the semaphore has no owner whose priority could be raised.

> 💡 Inheritance limits the damage, it doesn't remove the wait. H still waits for L's protected part. Keeping protected parts short is still the real fix.

---

## Deadlocks

A **deadlock** happens when tasks wait for each other in a circle. With two mutexes:

```c
/* task 1 */                               /* task 2 */
xSemaphoreTake(uart_mutex, portMAX_DELAY);  xSemaphoreTake(i2c_mutex, portMAX_DELAY);
xSemaphoreTake(i2c_mutex, portMAX_DELAY);   xSemaphoreTake(uart_mutex, portMAX_DELAY);
/* never gets here */                       /* never gets here */
```

If task 1 takes `uart_mutex` and is switched out just before taking `i2c_mutex`, and task 2 then takes `i2c_mutex`, each one waits forever for the mutex the other holds. Nothing crashes. Both tasks simply stop, and the rest of the program keeps running, which makes it hard to notice.

Ways to avoid it:

| Rule | How it helps |
|------|--------------|
| **Always take mutexes in the same order** | If every task takes `uart_mutex` before `i2c_mutex`, a circle can't form |
| **Hold only one mutex at a time** where possible | No second mutex, no circle |
| **Use a timeout instead of `portMAX_DELAY`** | `xSemaphoreTake` returns `pdFALSE` after the timeout. The task can give back what it holds, report the error, and try again |
| **Use a gatekeeper task** | Only one task touches the resource: no mutex needed |

### A task taking its own mutex twice

A normal mutex taken twice by the same task also deadlocks: the second take waits for the task itself. If a function that takes a mutex calls another function that takes the same one, use a **recursive mutex** (`xSemaphoreCreateRecursiveMutex`, with `configUSE_RECURSIVE_MUTEXES = 1`), which counts how often its owner took it. Better still, restructure the code so that the mutex is taken in one place.

---

## Mutex or Critical Section?

The [RAII lesson](../09-embedded-cpp/raii.md#a-guard-for-a-critical-section) used a critical section: interrupts off. Both protect shared data, at different costs:

| | Critical section | Mutex |
|---|---|---|
| Blocks | Everything, interrupts included | Only the tasks that want the same mutex |
| Good for | A few instructions: reading a 64-bit counter, updating two variables together | Longer operations: a whole line on a UART, a whole I2C transfer |
| Usable with interrupts | Protects against them | Interrupts can't use a mutex |
| In FreeRTOS | `taskENTER_CRITICAL()` / `taskEXIT_CRITICAL()` | `xSemaphoreTake()` / `xSemaphoreGive()` |

---

## The Same with CubeMX

With the CMSIS_V2 interface, mutexes are added under *Middleware → FREERTOS → Mutexes*:

| FreeRTOS | CMSIS-RTOS2 |
|----------|-------------|
| `xSemaphoreCreateMutex()` | `osMutexNew(NULL)` |
| `xSemaphoreTake(m, wait)` | `osMutexAcquire(m, wait)` |
| `xSemaphoreGive(m)` | `osMutexRelease(m)` |

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| Output or data still mixed up | One code path uses the shared resource without taking the mutex |
| Two tasks stop forever, the rest runs | Deadlock: two mutexes taken in different orders |
| A task stops at its second take of the same mutex | A normal mutex taken twice by the same task: restructure, or use a recursive mutex |
| A high-priority task reacts late | It waits for a mutex that a low-priority task holds for too long |
| Stop in `configASSERT` or a hard fault in an interrupt | A mutex was used in an interrupt handler |
| Priority inversion although a "mutex" is used | It is a binary semaphore: only `xSemaphoreCreateMutex()` gives priority inheritance |

---

## Try It Yourself

1. Run the [mutex example](../examples/10-mutex/README.md) and hold B1. Then give the two tasks different priorities (1 and 2) and hold B1 again. Why are the lines now mixed differently, or not at all?
2. Make the lines longer (200 characters). How does `waited_for_mutex` change?
3. Write two tasks that each increment a shared `uint32_t` 100 000 times, without protection, then print the result. Repeat with a mutex, and with `taskENTER_CRITICAL()`. Which is faster?
4. Build the deadlock from this lesson on purpose with two mutexes, then fix it by changing the order in one task.
5. Rewrite the example with a gatekeeper task: both printer tasks send their lines through a queue, and only the gatekeeper uses the UART.

---

⬅️ [Previous: Semaphores](semaphores.md) | [⬆️ FreeRTOS](README.md)
