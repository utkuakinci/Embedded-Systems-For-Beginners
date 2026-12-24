# Queues

Tasks that work alone are easy. Real programs need tasks that hand data to each other: a sensor task produces readings, a display task shows them. A global variable seems the obvious way, but two tasks touching it at the same time cause exactly the kind of rare bug that is hardest to find. A FreeRTOS **queue** passes data safely, in order, and lets the receiver sleep until something arrives. This lesson creates a queue, sends to it from a task and from an interrupt, and uses blocking and timeouts.

## Topics Covered

- Creating a queue
- Sending and receiving
- Blocking and timeouts
- Sending from an interrupt

## In Simple Terms

A queue is the **rail of order tickets** between the waiter and the cook. The waiter hangs up tickets, and the cook takes them down in the same order. If the rail is empty, the cook can wait for a ticket; if it is full, the waiter can wait for a free spot. Neither has to be there at the same moment.

**Example:** the sensor task hangs up a temperature every second, and the display task takes it down and shows it.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | UART through the ST-LINK |
| Potentiometer (optional) | Middle pin on A0, outer pins on 3V3 and GND |

All code in this lesson comes from the [queue example](../examples/10-queue/README.md).

---

## Why Not a Global Variable?

```c
volatile uint16_t latest_reading;        /* written by the sensor task, read by the display task */
volatile uint32_t new_reading;           /* 1 = there is a new value */
```

This looks harmless, but:

- **Readings get lost.** If the sensor writes twice before the display reads, the first value is gone.
- **The reader must poll.** The display task has to check `new_reading` again and again, wasting time, or check rarely and react late.
- **Bigger data tears.** A struct with several fields can be half updated when the other task is switched in. The [interrupts lesson](../04-gpio-and-interrupts/interrupts.md#watch-out-for-half-finished-updates) showed the same problem with interrupts, and preemptive tasks have it too.

A queue solves all three.

---

## Creating a Queue

A queue holds a fixed number of items, all of the same size:

```c
typedef struct
{
    source_t source;                     /* SOURCE_SENSOR or SOURCE_KEY */
    uint16_t value;                      /* the ADC reading, or the character */
} message_t;

static QueueHandle_t messages;

messages = xQueueCreate(10U, sizeof(message_t));   /* room for 10 messages */
configASSERT(messages != NULL);                    /* NULL: not enough heap */
```

FreeRTOS reserves 10 × `sizeof(message_t)` bytes from its heap, plus a small control block.

### Items are copied

`xQueueSend` **copies** the item into the queue, and `xQueueReceive` copies it out again. The sender can reuse or change its variable right after sending, and a local variable on the sender's stack is fine:

```c
message_t message = { SOURCE_SENSOR, raw };
xQueueSend(messages, &message, 0);       /* "message" can go out of scope now */
```

For large data, copying every byte would be slow and need a lot of queue memory. Then send a **pointer** to a buffer instead, and make sure the buffer stays valid and unchanged until the receiver is done with it.

---

## Sending and Receiving

```c
/* sensor task */
message_t message = { SOURCE_SENSOR, raw };
if (xQueueSend(messages, &message, pdMS_TO_TICKS(10)) != pdPASS)
{
    queue_full++;                        /* no room within 10 ms */
}

/* printer task */
message_t message;
if (xQueueReceive(messages, &message, pdMS_TO_TICKS(3000)) == pdPASS)
{
    /* use message.source and message.value */
}
else
{
    /* nothing arrived within 3 s */
}
```

Items come out in the order they went in: **first in, first out**. `xQueueSendToFront` puts an urgent item at the front instead.

| Function | Use |
|----------|-----|
| `xQueueSend(queue, &item, wait)` | Add an item at the back |
| `xQueueReceive(queue, &item, wait)` | Take the oldest item out |
| `xQueuePeek(queue, &item, wait)` | Copy the oldest item without removing it |
| `uxQueueMessagesWaiting(queue)` | How many items are in the queue now |

---

## Blocking and Timeouts

The last argument of `xQueueSend` and `xQueueReceive` says how long to wait, in ticks, if the queue is full or empty:

| Wait | Behavior |
|------|----------|
| `0` | Don't wait: return at once, successful or not |
| `pdMS_TO_TICKS(n)` | Wait up to `n` ms. The task is **blocked** meanwhile and uses no processor time |
| `portMAX_DELAY` | Wait forever (with `INCLUDE_vTaskSuspend = 1`, as in the examples) |

The receiver doesn't poll. The printer task in the example spends nearly all its time blocked in `xQueueReceive`. The moment a message arrives, FreeRTOS makes it ready, and if its priority is high enough, it runs immediately.

```mermaid
sequenceDiagram
    participant S as sensor task (priority 2)
    participant Q as queue
    participant P as printer task (priority 1)
    P->>Q: xQueueReceive(wait up to 3 s)
    Note over P: blocked
    S->>Q: xQueueSend(A0 = 2187)
    Q-->>P: message arrives: printer becomes ready
    Note over S: sensor continues, then blocks in vTaskDelay
    Note over P: printer runs and prints "A0 = 2187"
```

A **timeout** is useful information too. When the printer task waits 3 seconds without a message, it prints `nothing new for 3 s`. The same pattern detects a sensor that stopped sending, or a device that no longer answers.

### When the queue is full

If the producer is faster than the consumer for a while, the queue fills up. The producer then has three choices:

- Wait (a timeout greater than 0): it slows down to the consumer's speed.
- Give up and count it (timeout 0, as the example's `queue_full`).
- Use a longer queue, if the bursts are short and the average rate is fine.

In the example, paste a long text into the terminal: "more waiting" shows the queue filling up and the printer catching up.

---

## Sending from an Interrupt

An interrupt handler must **never block**: it can't wait for room in a queue. Every FreeRTOS function used in an interrupt has a special version ending in `FromISR`, which never waits:

```c
void USART2_IRQHandler(void)
{
    uint32_t status = USART2_SR;

    if ((status & ((1U << 5) | (1U << 3))) != 0U)          /* RXNE or ORE */
    {
        message_t message = { SOURCE_KEY, (uint16_t)(USART2_DR & 0xFFU) };
        BaseType_t higher_priority_task_woken = pdFALSE;

        if (xQueueSendFromISR(messages, &message, &higher_priority_task_woken) != pdPASS)
        {
            queue_full++;
        }

        portYIELD_FROM_ISR(higher_priority_task_woken);
    }
}
```

### `higher_priority_task_woken`

Sending may wake a task that waits for the queue. If that task has a **higher priority** than the task that was running when the interrupt came, it should run next, not the interrupted task. `xQueueSendFromISR` sets `higher_priority_task_woken` to `pdTRUE` in that case, and `portYIELD_FROM_ISR` requests the task switch for the moment the handler returns.

Without `portYIELD_FROM_ISR`, the woken task would only run at the next tick, up to 1 ms later.

### Interrupt priorities

Only interrupts with a priority **numerically equal to or greater than** `configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY` (5 in the examples) may call `FromISR` functions:

```text
NVIC priority   0 ─ 1 ─ 2 ─ 3 ─ 4 │ 5 ─ 6 ─ 7 ─ ... ─ 15
                more urgent        │ less urgent
                must not call      │ may call FromISR functions
                FreeRTOS at all    │ (masked during FreeRTOS critical sections)
```

FreeRTOS protects its own data by masking interrupts of priority 5 and below during short critical sections. Interrupts above that line are never delayed by FreeRTOS, but they can't use it either. The examples give their interrupts priority 6:

```c
NVIC_IPR_BYTE(USART2_IRQn) = (uint8_t)(6U << 4);   /* only the upper 4 bits exist */
```

> ⚠️ An interrupt left at the reset priority 0 that calls a `FromISR` function corrupts FreeRTOS's lists. The ARM_CM4F port checks this with `configASSERT` in `vPortValidateInterruptPriority()`, and stops there.

Also enable an interrupt only after the queue it uses exists. The example creates the queue first, then enables the USART2 interrupt.

---

## The Same with CubeMX

With the CMSIS_V2 interface, queues are added under *Middleware → FREERTOS → Tasks and Queues*. The generated code uses the CMSIS names:

| FreeRTOS | CMSIS-RTOS2 |
|----------|-------------|
| `xQueueCreate(10, sizeof(message_t))` | `osMessageQueueNew(10, sizeof(message_t), NULL)` |
| `xQueueSend(q, &m, wait)` | `osMessageQueuePut(q, &m, 0, wait)` |
| `xQueueReceive(q, &m, wait)` | `osMessageQueueGet(q, &m, NULL, wait)` |
| `xQueueSendFromISR(...)` | `osMessageQueuePut(q, &m, 0, 0)`, the CMSIS layer detects the interrupt itself |

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The program stops in `configASSERT` when the first character arrives | The interrupt's priority is too urgent (numerically below 5) |
| Crash or hard fault when an interrupt sends | The interrupt was enabled before the queue was created: the handle is still `NULL` |
| The received data is garbage | The item size given to `xQueueCreate` doesn't match what is sent, or a pointer was sent and the buffer changed in the meantime |
| A woken task reacts up to 1 ms late | `portYIELD_FROM_ISR` is missing |
| Messages get lost under load | The queue is too short, or the consumer's priority too low: count failed sends |
| A task blocks forever | `portMAX_DELAY` and nobody ever sends |

---

## Try It Yourself

1. Run the [queue example](../examples/10-queue/README.md). Change the queue length to 2 and paste a long text. What happens to `queue_full`?
2. Give the printer task priority 3 instead of 1. Does the output change? Why does the order of messages stay the same?
3. Remove `portYIELD_FROM_ISR` from the handler. Can you see a difference? Measure the delay with a GPIO pin and an oscilloscope.
4. Add a third message source: B1, polled by a new task, sends `SOURCE_BUTTON` messages.
5. Make the sensor send the average of 10 readings instead of single readings, using a second queue between a sampling task and an averaging task.

---

⬅️ [Previous: Tasks](tasks.md) | [⬆️ FreeRTOS](README.md) | [Next: Semaphores](semaphores.md) ➡️
