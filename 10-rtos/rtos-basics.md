# What Is an RTOS?

Every example so far has had one `while (1)` loop that does everything: read the button, blink the LED, print text. That works well, until the jobs start getting in each other's way. A **real-time operating system** (RTOS) lets you write each job as its own simple loop and decides, many times per second, which one runs. This lesson shows where the single loop reaches its limits, how an RTOS switches between jobs, what "real-time" really means, and how FreeRTOS is added to the examples.

## Topics Covered

- The super loop and its limits
- The scheduler and the tick
- What "real-time" means
- Adding FreeRTOS to a project

## In Simple Terms

A microcontroller with one core is **one cook with several dishes**. In a **super loop**, the cook works on the dishes in a fixed order, even if something is burning. An **RTOS** is the kitchen manager who says "leave the salad, stir the sauce now". There is still only one cook; the manager just switches them quickly and at the right moments.

**Example:** the LED blinks, the sensor is read, and text is printed, each written as its own simple loop, and they all appear to run at once.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | |
| LED and 330 Ω resistor (optional) | On D12 (PA6), as in [GPIO Output](../04-gpio-and-interrupts/gpio-output.md#wiring) |

---

## The Super Loop and Its Limits

The programs of the earlier modules are **super loops**:

```c
while (1)
{
    read_button();
    update_led();
    read_sensor();
    print_status();
}
```

Simple and predictable, as long as every function is quick. Now let the LED blink with a delay:

```c
while (1)
{
    led_on();
    delay_ms(500);       /* nothing else happens for 500 ms */
    led_off();
    delay_ms(500);
    read_button();       /* a short press in the meantime is missed */
}
```

The usual fix is to never wait: every job checks the time and remembers where it was, as a **state machine**:

```c
while (1)
{
    if ((now() - last_blink) >= 500U) { toggle_led(); last_blink += 500U; }
    if (button_changed())             { handle_button(); }
    if ((now() - last_print) >= 2000U) { print_status(); last_print += 2000U; }
}
```

This works, and for small programs it is often the best solution. But it has limits:

| Limit | Why |
|-------|-----|
| **Every job must be cut into small steps** | A job that naturally waits (send a command, wait for the answer, send the next) becomes a state machine with many states |
| **The worst-case reaction time is the whole loop** | If `print_status()` takes 4 ms, the button waits up to 4 ms, whatever its importance |
| **No priorities** | All jobs take their turn in the same order |
| **Interrupts only move the problem** | Handlers must stay short, so the real work still happens in the loop |

---

## Tasks and the Scheduler

With an RTOS, each job becomes a **task**: a function with its own endless loop, as if it had the processor to itself:

```c
static void blink_task(void *parameter)
{
    for (;;)
    {
        toggle(LD2_PIN);
        vTaskDelay(pdMS_TO_TICKS(500));   /* "wake me in 500 ms" */
    }
}
```

`vTaskDelay` doesn't waste time in a loop. The task is put aside (**blocked**) for 500 ms, and the processor runs other tasks meanwhile. Writing the blinking LED is as simple as with `delay_ms`, but nothing else stops.

The part of the RTOS that decides which task runs is the **scheduler**. Its main rule in FreeRTOS: **the highest-priority task that is ready to run gets the processor.**

```text
priority
   3   hog       ............................................   (blocked)
   2   monitor   ......██..........................██........   prints every 2 s
   1   blink     ██.........██...........██...........██.....   toggles every 500 ms
   1   pulse     .█..█..█..█..█..█..█..█..█..█..█..█..█..█..█   toggles every 100 ms
   0   idle      ░ ░░ ░░ ░  ░ ░░ ░░ ░░ ░ ░ ░░ ░░ ░ ░  ░░ ░ ░░   runs when nothing else can
                 ──────────────────────────────────────────────► time
```

Most of the time, every task is blocked, and FreeRTOS runs its own **idle task** at priority 0. A real program spends most of its time waiting.

### The tick

How does the scheduler get control back from a running task? Through a timer interrupt, the **tick**. In the examples, FreeRTOS uses SysTick at 1000 Hz (`configTICK_RATE_HZ`): every millisecond, it checks whether a blocked task's time is up, and whether another task should run now.

So time in FreeRTOS is counted in ticks. `pdMS_TO_TICKS(500)` converts milliseconds into ticks: 500 at a 1 ms tick.

### The context switch

To switch from one task to another, FreeRTOS saves the processor's registers of the running task on that task's **own stack**, and loads the registers of the next task from its stack. The next task continues exactly where it stopped, as if nothing had happened. This is the **context switch**, and it takes a few microseconds.

On the Cortex-M4, FreeRTOS does it in the **PendSV** exception, set to the lowest priority, so that it never delays a real interrupt (the ARM_CM4F port: `portNVIC_PENDSV_PRI`). A task switch is requested from the tick, from an interrupt, or whenever a task blocks or wakes another one.

```mermaid
sequenceDiagram
    participant B as blink task
    participant K as FreeRTOS
    participant P as pulse task
    B->>K: vTaskDelay(500 ms)
    Note over K: save blink's registers on blink's stack
    K->>P: load pulse's registers from pulse's stack
    Note over P: runs until it blocks
    P->>K: xTaskDelayUntil(100 ms)
    Note over K: idle until the next tick that wakes someone
```

Every task needs its own stack, so an RTOS needs more RAM than a super loop: the examples give each task 512 to 1024 bytes.

---

## What "Real-Time" Means

"Real-time" doesn't mean fast. It means **on time, every time**: the system reacts within a known, guaranteed maximum time, its **deadline**.

| Kind | Missing a deadline means | Example |
|------|-------------------------|---------|
| **Hard real-time** | Failure, possibly danger | Airbag, motor commutation, brake control |
| **Soft real-time** | Worse quality, but no failure | Audio playback with a short gap, a display that updates late |

An RTOS helps with deadlines because it is **deterministic**: with priorities, you can work out the longest time before an important task runs. A desktop operating system optimizes for average speed and fairness. It can pause any program for many milliseconds.

> 💡 An RTOS doesn't make a slow program fast, and it doesn't add a second processor core. It only decides better **when** each job runs. The total amount of work stays the same, plus a little for the switching.

---

## FreeRTOS

[FreeRTOS](https://www.freertos.org) is one of the most widely used RTOSes for microcontrollers. It is small, written in C, and released under the MIT license. The kernel is only a handful of files:

| File | Contents |
|------|----------|
| `tasks.c` | Tasks and the scheduler |
| `queue.c` | Queues, and the semaphores and mutexes built on them |
| `list.c` | The lists the scheduler uses internally |
| `timers.c` | Software timers (switched off in the examples) |
| `portable/GCC/ARM_CM4F/port.c` | The part for this processor and compiler: context switch, tick, interrupt handling |
| `portable/MemMang/heap_4.c` | The memory allocator for tasks and queues |

### How the examples use it

The kernel is included as a **git submodule** in [examples/freertos/kernel](../examples/freertos/README.md), pinned to release V11.3.3. After cloning the repository, fetch it once:

```bash
git submodule update --init
```

Each FreeRTOS example's `Makefile` adds one line, which brings in the kernel sources, the include paths, and the right compiler options:

```make
TARGET = rtos_tasks
SRCS   = main.c

include ../freertos/freertos.mk
include ../common/common.mk
```

The example's `main()` sets up the hardware, creates the tasks, and starts the scheduler:

```c
int main(void)
{
    hardware_init();

    xTaskCreate(blink_task, "blink", 128U, NULL, 1U, NULL);
    xTaskCreate(pulse_task, "pulse", 128U, NULL, 1U, NULL);

    vTaskStartScheduler();               /* never returns */
}
```

### `FreeRTOSConfig.h`

Every FreeRTOS project has a [FreeRTOSConfig.h](../examples/freertos/FreeRTOSConfig.h) that sets the kernel's options. The most important ones in the examples:

| Setting | Value | Meaning |
|---------|-------|---------|
| `configCPU_CLOCK_HZ` | 16 000 000 | The core clock, for the tick timer |
| `configTICK_RATE_HZ` | 1000 | 1 tick = 1 ms |
| `configMAX_PRIORITIES` | 5 | Task priorities 0 to 4 |
| `configTOTAL_HEAP_SIZE` | 16 KB | Memory for tasks, stacks, and queues |
| `configCHECK_FOR_STACK_OVERFLOW` | 2 | Check every task's stack at every switch |

It also connects the port's three exception handlers to the names in the shared [startup code](../examples/common/startup.c):

```c
#define vPortSVCHandler      SVC_Handler       /* starts the first task */
#define xPortPendSVHandler   PendSV_Handler    /* the context switch */
#define xPortSysTickHandler  SysTick_Handler   /* the tick */
```

The CI checks that the vector table really points to them.

### Hardware floating point

The ARM_CM4F port saves the FPU registers on a context switch, so it needs code built for the FPU. The FreeRTOS examples are compiled with `-mfloat-abi=hard -mfpu=fpv4-sp-d16`, and the startup code switches the FPU on before `main()`. The other examples in this repository still use software floating point.

### What it costs

Measured by GitHub Actions for the [tasks example](../examples/10-tasks/README.md):

| | Size |
|---|---|
| Flash (`text`) | 5908 bytes, kernel included |
| RAM (`bss`) | 16 692 bytes, of which 16 384 are the FreeRTOS heap (`configTOTAL_HEAP_SIZE`) |

The examples with queues, semaphores, or mutexes need about 8.1 to 8.4 KB of flash. Out of 512 KB of flash and 128 KB of RAM, that leaves plenty.

### With CubeMX

CubeMX can add FreeRTOS too: *Middleware and Software Packs → FREERTOS*, with the *CMSIS_V2* interface. It then generates `osThreadNew()` calls, a thin wrapper around `xTaskCreate()`. Because FreeRTOS takes SysTick, CubeMX asks you to give the HAL's own time base (`HAL_Delay`) to another timer, for example TIM6, in *System Core → SYS → Timebase Source*.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| `FreeRTOS.h: No such file or directory`, or the `kernel` folder is empty | The submodule wasn't fetched: `git submodule update --init` |
| The program stops in `configASSERT` right after the start | Usually an interrupt priority problem, or a missing handler connection |
| Nothing runs after `vTaskStartScheduler()` | Not enough heap to create the idle task: `main()` continues after the call |
| The timing is wrong by a large factor | `configCPU_CLOCK_HZ` doesn't match the real clock |
| A task that never blocks freezes all lower-priority tasks | Expected: the highest-priority ready task always runs. Every task must block sometimes |

---

## Try It Yourself

1. Run the [tasks example](../examples/10-tasks/README.md) and hold B1. Explain why `monitor` stops printing, although `hog` doesn't print anything.
2. Write the blink and pulse jobs of the example as one super loop without FreeRTOS, using SysTick. Which version is easier to change?
3. Change `configTICK_RATE_HZ` to 100. What changes, and what does `pdMS_TO_TICKS(5)` become?
4. Find `vTaskStartScheduler` in `tasks.c` and follow it: where is the idle task created?
5. Think of a device you know (a washing machine, a drone, a 3D printer). Which of its jobs have hard deadlines, which soft ones?

---

[⬆️ FreeRTOS](README.md) | [Next: Tasks](tasks.md) ➡️
