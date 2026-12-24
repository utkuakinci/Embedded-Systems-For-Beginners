# Semaphores

Sometimes a task doesn't need data, only a signal: "the button was pressed", "the conversion is done", "a packet has arrived". A **semaphore** carries exactly that. The most common use is between an interrupt and a task: the handler gives the signal and returns at once, and the task does the real work. This lesson uses binary and counting semaphores, wakes a task from an interrupt, and shows task notifications, a faster and smaller alternative.

## Topics Covered

- Binary semaphores
- Counting semaphores
- Waking a task from an interrupt
- Task notifications as a lighter alternative

## In Simple Terms

A **binary semaphore** is the **bell on the kitchen counter**. It carries no details, only "something is ready", and whoever is waiting for it wakes up. A **counting semaphore** is the display at a parking garage: it shows how many spaces are free, and at zero you wait.

**Example:** the button interrupt rings the bell and returns at once. The button task wakes up and does the longer work.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | B1 and LD2 on the board, UART through the ST-LINK |
| LED and 330 Ω resistor (optional) | On D12 (PA6), as in [GPIO Output](../04-gpio-and-interrupts/gpio-output.md#wiring) |

All code in this lesson comes from the [semaphore example](../examples/10-semaphore/README.md), unless noted otherwise.

---

## Why Signal Instead of Working in the Interrupt?

The [interrupts lesson](../04-gpio-and-interrupts/interrupts.md#keep-handlers-short) said: keep handlers short. Printing, waiting for a device, or debouncing don't belong in a handler. Without an RTOS, the handler sets a flag, and the main loop polls it. With an RTOS, the handler **gives a semaphore**, and a task that was **blocked** on it wakes up:

```mermaid
sequenceDiagram
    participant I as EXTI15_10_IRQHandler
    participant S as button_semaphore
    participant T as button task
    T->>S: xSemaphoreTake(portMAX_DELAY)
    Note over T: blocked, uses no CPU time
    I->>S: xSemaphoreGiveFromISR()
    Note over I: returns at once
    S-->>T: wakes up
    Note over T: toggles LD2, prints, debounces
```

No polling, no wasted time, and the task can use everything that a handler can't: delays, printing, other blocking calls.

---

## Binary Semaphores

A binary semaphore is either **available** (1) or **taken** (0):

| Function | Effect |
|----------|--------|
| `xSemaphoreCreateBinary()` | Creates it, starting as **taken** (0) |
| `xSemaphoreGive(s)` / `xSemaphoreGiveFromISR(s, &woken)` | Makes it available. If it already was, nothing changes |
| `xSemaphoreTake(s, wait)` | Takes it if available. Otherwise blocks for up to `wait` ticks |

### The button interrupt

```c
void EXTI15_10_IRQHandler(void)
{
    if ((EXTI_PR & (1U << B1_PIN)) != 0U)
    {
        EXTI_PR = (1U << B1_PIN);            /* clear the pending bit (rc_w1) */

        BaseType_t woken = pdFALSE;
        xSemaphoreGiveFromISR(button_semaphore, &woken);
        portYIELD_FROM_ISR(woken);           /* switch to the button task right away */
    }
}
```

`woken` and `portYIELD_FROM_ISR` work exactly as with queues ([Queues](queues.md#higher_priority_task_woken)). The interrupt's priority must be 5 or numerically higher; the example uses 6.

### The button task

```c
static void button_task(void *parameter)
{
    for (;;)
    {
        xSemaphoreTake(button_semaphore, portMAX_DELAY);   /* sleep until pressed */

        presses++;
        toggle(LD2_PIN);
        print_count();

        vTaskDelay(pdMS_TO_TICKS(50));       /* let the contacts settle */
        xSemaphoreTake(button_semaphore, 0); /* drop a "give" from a bounce, if any */
    }
}
```

### Binary means "at least once"

A bouncing button causes several interrupts per press. A binary semaphore can't count them: three gives in a row leave it simply "available". The task wakes up once. After its 50 ms debounce delay, it takes the semaphore once more without waiting, to throw away a give that arrived during the delay. In the example, `button_interrupts` counts the interrupts, bounces included, and `presses` counts what the task saw.

This is also the main limit of a binary semaphore: if events can arrive faster than the task handles them, some are merged. For that, count them.

---

## Counting Semaphores

A **counting semaphore** holds a number between 0 and a maximum. Each give adds 1 (up to the maximum), each take subtracts 1, and a take at 0 blocks:

```c
SemaphoreHandle_t s = xSemaphoreCreateCounting(10U, 0U);   /* maximum 10, starts at 0 */
```

Two typical uses:

| Use | Start value | Meaning |
|-----|-------------|---------|
| **Counting events** | 0 | Each interrupt gives once. The task takes once per event and handles every one, even if several arrived while it was busy |
| **Managing resources** | The number of resources | 3 free buffers: start at 3. A task takes one before using a buffer, and gives it back after. With all 3 in use, the next task waits |

The second use is the parking garage from the introduction:

```c
static SemaphoreHandle_t free_buffers;

free_buffers = xSemaphoreCreateCounting(3U, 3U);     /* 3 buffers, all free */

/* in any task */
xSemaphoreTake(free_buffers, portMAX_DELAY);          /* wait for a free buffer */
use_a_buffer();
xSemaphoreGive(free_buffers);                         /* give it back */
```

---

## Task Notifications: the Lighter Alternative

A semaphore is a separate object with its own memory. Very often, though, exactly **one** task waits for the signal. For that case, every FreeRTOS task already has a built-in **notification value**, a 32-bit counter, which can be used like a semaphore without creating anything.

The example's timer task uses one. TIM2 interrupts 10 times per second:

```c
void TIM2_IRQHandler(void)
{
    if ((TIM2_SR & (1U << 0)) != 0U)         /* UIF */
    {
        TIM2_SR = ~(1U << 0);

        BaseType_t woken = pdFALSE;
        vTaskNotifyGiveFromISR(timer_task_handle, &woken);   /* the task's counter + 1 */
        portYIELD_FROM_ISR(woken);
    }
}

static void timer_task(void *parameter)
{
    for (;;)
    {
        uint32_t pending = ulTaskNotifyTake(pdTRUE, portMAX_DELAY);   /* wait, then read and clear */
        timer_wakeups += pending;
        /* ... toggle the external LED on every 5th wake-up ... */
    }
}
```

| Function | Like |
|----------|------|
| `xTaskNotifyGive(task)` / `vTaskNotifyGiveFromISR(task, &woken)` | Giving a counting semaphore that belongs to `task` |
| `ulTaskNotifyTake(pdTRUE, wait)` | Taking all at once: returns the count and clears it to 0 |
| `ulTaskNotifyTake(pdFALSE, wait)` | Taking one: returns the count and subtracts 1 |

`ulTaskNotifyTake(pdTRUE, ...)` returns how many notifications arrived, so no event is lost even if several came while the task was busy.

### Notification or semaphore?

| | Semaphore | Task notification |
|---|---|---|
| Memory | A separate object from the heap | Already part of every task |
| Speed | Normal | Faster: no separate object to update. The FreeRTOS documentation recommends them for this reason |
| Who can wait | Any number of tasks | Only the one task it is sent to |
| Sender must know | The semaphore | The receiving task's handle |

Use a notification when one specific task waits for one kind of event. Use a semaphore when several tasks might wait, or when the sender shouldn't need to know which task handles the event.

---

## The Same with CubeMX

With the CMSIS_V2 interface, semaphores are added under *Middleware → FREERTOS → Timers and Semaphores*:

| FreeRTOS | CMSIS-RTOS2 |
|----------|-------------|
| `xSemaphoreCreateBinary()` | `osSemaphoreNew(1, 0, NULL)` |
| `xSemaphoreCreateCounting(10, 0)` | `osSemaphoreNew(10, 0, NULL)` |
| `xSemaphoreTake(s, wait)` | `osSemaphoreAcquire(s, wait)` |
| `xSemaphoreGive(s)` and the `FromISR` version | `osSemaphoreRelease(s)` |
| Task notifications | `osThreadFlagsSet()` and `osThreadFlagsWait()` |

In a HAL project, the give goes into the HAL callback, for example `HAL_GPIO_EXTI_Callback()`, which the HAL calls from the interrupt.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The task never wakes up | The interrupt isn't enabled, or gives a different semaphore than the task takes |
| The task runs once right after the start, without an event | The semaphore was created available: a binary semaphore must start taken (`xSemaphoreCreateBinary` does that) |
| Events are lost when they come quickly | A binary semaphore merges them: use a counting semaphore or `ulTaskNotifyTake(pdTRUE, ...)` |
| Stop in `configASSERT` inside the interrupt | The interrupt's priority is too urgent for `FromISR` functions |
| Hard fault at the first interrupt | The interrupt was enabled before the semaphore or the task handle existed |
| `xSemaphoreTake` in an interrupt handler | Not allowed: an interrupt must never block. Use `xSemaphoreTakeFromISR` if you really must |

---

## Try It Yourself

1. Run the [semaphore example](../examples/10-semaphore/README.md). Press B1 many times and compare `button_interrupts` with `presses`.
2. Remove the debounce part (the `vTaskDelay` and the second take). How often does one press now count twice?
3. Replace the binary semaphore with a counting semaphore of maximum 10, without the debounce part. What does `presses` count now?
4. Make the timer task slow: add a 300 ms busy loop. Does it miss timer events? Look at the values `ulTaskNotifyTake` returns.
5. Replace the timer task's notification with a binary semaphore, and repeat exercise 4. Which events get lost?

---

⬅️ [Previous: Queues](queues.md) | [⬆️ FreeRTOS](README.md) | [Next: Mutexes](mutexes.md) ➡️
