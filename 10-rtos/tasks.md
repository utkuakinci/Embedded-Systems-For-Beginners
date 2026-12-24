# Tasks

A **task** is the basic building block of a FreeRTOS program: a function with its own endless loop, its own stack, and a priority. This lesson creates tasks, follows them through their states, shows how priorities decide who runs, compares the two ways of waiting, and explains how big a task's stack has to be.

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

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | LD2 and B1 on the board, UART through the ST-LINK |
| LED and 330 Ω resistor (optional) | On D12 (PA6), as in [GPIO Output](../04-gpio-and-interrupts/gpio-output.md#wiring) |

All code in this lesson comes from the [tasks example](../examples/10-tasks/README.md).

---

## Creating a Task

A task function takes one `void *` parameter and never returns:

```c
static void blink_task(void *parameter)
{
    (void)parameter;                     /* not used here */

    for (;;)                             /* a task never returns */
    {
        toggle(LD2_PIN);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
```

`xTaskCreate()` turns it into a task:

```c
TaskHandle_t blink_handle;

BaseType_t ok = xTaskCreate(blink_task,      /* the function */
                            "blink",         /* a name, for the debugger */
                            128U,            /* stack size in words */
                            NULL,            /* the parameter passed to the function */
                            1U,              /* priority */
                            &blink_handle);  /* the handle, or NULL if not needed */
```

| Argument | Meaning |
|----------|---------|
| Stack size | In **words**, not bytes: "the number of variables the stack can hold" (`task.h`). On the Cortex-M4, a stack word is 4 bytes, so 128 means 512 bytes |
| Parameter | Any pointer. The [mutex example](../examples/10-mutex/README.md) runs the same function as two tasks, each with a different text to print |
| Priority | 0 (lowest, the idle task) to `configMAX_PRIORITIES - 1`: 4 in the examples |
| Handle | Used later to refer to the task, for example to read its stack usage or to notify it |

`xTaskCreate` takes the task's memory, its control block and its stack, from the FreeRTOS heap. It returns `pdPASS`, or an error if the heap is full.

Tasks created before `vTaskStartScheduler()` start running when the scheduler starts. A task can also create other tasks while it runs.

> ⚠️ A task function must never reach its end. If a task has finished its work, it deletes itself with `vTaskDelete(NULL)`. Returning from it is an error: with `configASSERT` defined, FreeRTOS stops there.

---

## Task States

Every task is always in one of four states:

```mermaid
stateDiagram-v2
    [*] --> Ready: xTaskCreate()
    Ready --> Running: the scheduler picks it
    Running --> Ready: a higher-priority task becomes ready,<br/>or its time slice ends
    Running --> Blocked: vTaskDelay(), waits for a queue,<br/>semaphore, or notification
    Blocked --> Ready: the time is up, or the event happened
    Running --> Suspended: vTaskSuspend()
    Ready --> Suspended: vTaskSuspend()
    Blocked --> Suspended: vTaskSuspend()
    Suspended --> Ready: vTaskResume()
```

| State | Meaning |
|-------|---------|
| **Running** | It has the processor. With one core, exactly one task is running |
| **Ready** | It could run, but a task with the same or a higher priority has the processor |
| **Blocked** | It waits: for time to pass, or for an event. It uses no processor time at all |
| **Suspended** | Taken out of scheduling until another task resumes it. Rarely needed |

A good FreeRTOS program keeps almost every task **blocked** almost all the time. When all are blocked, the idle task runs.

---

## Priorities and Preemption

The rule: **the highest-priority task that is ready runs.** When a task with a higher priority becomes ready, for example because its delay ended or an interrupt gave it a semaphore, it takes the processor at once, in the middle of whatever the lower-priority task was doing. This is **preemption** (`configUSE_PREEMPTION = 1`).

Tasks with the **same** priority take turns: at every tick, the next one gets the processor (**time slicing**, `configUSE_TIME_SLICING = 1`).

### Starvation

What happens when a high-priority task never blocks? The example's `hog` task (priority 3) shows it:

```c
static void hog_task(void *parameter)
{
    for (;;)
    {
        hogging = b1_held();

        if (!hogging)
        {
            vTaskDelay(pdMS_TO_TICKS(10));   /* normally blocked most of the time */
        }
        /* while B1 is held: never blocks */
    }
}
```

While B1 is held, `hog` is always ready, and nothing with a lower priority runs: both LEDs freeze, and the `monitor` task (priority 2) stops printing. This is **starvation**. Interrupts still work, because they aren't tasks.

How to choose priorities:

- **Short, urgent jobs get high priorities**: reacting to a button, reading a sensor at an exact rate, handling received data.
- **Long, unhurried jobs get low priorities**: printing, updating a display, logging.
- **Every task must block regularly.** A task that computes for a long time belongs at a low priority, or must call `vTaskDelay` now and then.

---

## Waiting: `vTaskDelay` and `xTaskDelayUntil`

There are two ways to wait for time to pass. The difference shows in periodic tasks:

```c
/* relative: wait 100 ms from now */
for (;;)
{
    do_work();                           /* takes some time, maybe not always the same */
    vTaskDelay(pdMS_TO_TICKS(100));
}

/* absolute: wake up every 100 ms, measured from the last wake-up */
TickType_t last_wake = xTaskGetTickCount();
for (;;)
{
    do_work();
    xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(100));
}
```

```text
vTaskDelay:        |work|──100 ms──|work|──100 ms──|work|──100 ms──
                   period = work time + 100 ms: drifts

xTaskDelayUntil:   |work|────────|work|────────|work|────────
                   |←─ 100 ms ──→|←─ 100 ms ──→|
                   period = exactly 100 ms
```

| | `vTaskDelay(n)` | `xTaskDelayUntil(&last, n)` |
|---|---|---|
| Waits | `n` ticks from **now** | Until `last + n`, then updates `last` |
| Period | Work time + `n`: drifts | Exactly `n` ticks, as long as the work is shorter |
| Good for | "Check again a little later" | Sampling at a fixed rate, control loops, blinking with exact timing |

In the example, `pulse` uses `xTaskDelayUntil` and toggles exactly every 100 ms. `blink` uses `vTaskDelay`, which is fine for an LED.

Both functions take **ticks**. Always convert with `pdMS_TO_TICKS()`, so the code still works if the tick rate changes.

---

## Stack Size

Every task has its own stack for its local variables, function calls, and the registers saved when it is switched out. Too small, and the stack overflows into other memory. Too large, and RAM is wasted.

### How much does a task use?

FreeRTOS fills every new stack with a known pattern. `uxTaskGetStackHighWaterMark()` counts how much of the pattern was never overwritten: the **unused** part, at the worst moment so far.

```c
uint32_t unused_bytes = uxTaskGetStackHighWaterMark(blink_handle) * 4U;   /* it counts words */
```

The example's `monitor` task prints this for every task every 2 seconds. Run the program, use every feature (press the buttons, send input), and look at the numbers:

- **Much unused:** the stack can be made smaller.
- **Close to 0:** the stack is too small. Give it more.

What makes a stack grow:

| Cause | Example |
|-------|---------|
| Local arrays and structs | `char text[64];` takes 64 bytes while the function runs |
| Deep function calls | Each call level adds its saved registers and local variables |
| Library functions | `printf` can need several hundred bytes |
| FPU registers | When a task that has used the FPU is switched out, up to 34 extra words are saved on its stack: S0 to S31, FPSCR, and one reserved word |

### Stack overflow detection

With `configCHECK_FOR_STACK_OVERFLOW = 2`, FreeRTOS checks the end of each task's stack at every context switch. If the pattern there is damaged, it calls `vApplicationStackOverflowHook()`. In the examples, [hooks.c](../examples/freertos/hooks.c) stores the task's name and stops:

```c
void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    overflowed_task = name;              /* look at this in the debugger */
    taskDISABLE_INTERRUPTS();
    for (;;) { }
}
```

The check catches most overflows, but not all: a large local array can jump over the checked area. Start with generous stacks, measure, then shrink.

---

## The Same with CubeMX

With FreeRTOS and the CMSIS_V2 interface in CubeMX, tasks are added under *Middleware → FREERTOS → Tasks and Queues*. CubeMX generates them with `osThreadNew()`:

```c
const osThreadAttr_t blink_attributes = {
    .name       = "blink",
    .stack_size = 128 * 4,               /* CMSIS counts bytes, not words */
    .priority   = (osPriority_t) osPriorityNormal,
};
blinkHandle = osThreadNew(StartBlinkTask, NULL, &blink_attributes);
```

Inside the generated task functions, you can use FreeRTOS functions such as `vTaskDelay` directly, or the CMSIS versions such as `osDelay`.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| Lower-priority tasks never run | A higher-priority task never blocks: it busy-waits or polls without a delay |
| A task runs once and the program stops | The task function returned instead of looping or calling `vTaskDelete(NULL)` |
| The program stops in the stack overflow hook | The task's stack is too small: check its high water mark |
| Random crashes after adding a local array | Stack overflow that the check didn't catch |
| A periodic job drifts slowly | `vTaskDelay` instead of `xTaskDelayUntil` |
| `xTaskCreate` returns an error | The FreeRTOS heap is full: `configTOTAL_HEAP_SIZE` or smaller stacks |
| The stack is 4 times bigger or smaller than intended | Bytes and words confused: `xTaskCreate` counts words, CMSIS `osThreadNew` counts bytes |

---

## Try It Yourself

1. Run the [tasks example](../examples/10-tasks/README.md). Give `hog` priority 1 instead of 3 and hold B1 again. What changes, and why do the LEDs still blink?
2. Replace `xTaskDelayUntil` in `pulse_task` with `vTaskDelay`, and add a busy loop of about 20 ms before it. Compare the blink rate with the original.
3. Add a local array `char buffer[400];` to `blink_task` and fill it. What does the monitor show? Make the array larger until the overflow hook stops the program.
4. Add a fifth task with priority 4 that toggles LD2 every 50 ms. What happens to `blink`?
5. Write a task that does its job three times, then deletes itself with `vTaskDelete(NULL)`. What does the monitor's free heap show before and after?

---

⬅️ [Previous: What Is an RTOS?](rtos-basics.md) | [⬆️ FreeRTOS](README.md) | [Next: Queues](queues.md) ➡️
