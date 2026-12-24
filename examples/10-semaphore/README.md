# FreeRTOS: Semaphore and Task Notification

Two interrupts wake two tasks:

- The **B1** interrupt gives a **binary semaphore**. The button task wakes up, toggles LD2, and prints how often B1 was pressed.
- **TIM2** interrupts 10 times per second and sends a **task notification**. The timer task toggles the external LED on every fifth one.

The handlers only signal; the tasks do the work.

It belongs to the lesson [Semaphores](../../10-rtos/semaphores.md).

## Wiring

Optional: an LED with a 330 Ω resistor on **D12** (PA6), as in [GPIO Output](../../04-gpio-and-interrupts/gpio-output.md#wiring).

## Try It

Open a serial terminal at **115200 baud** and press reset (B2). Press **B1** a few times:

```text
FreeRTOS semaphore example. Press B1.
B1 pressed, 1 times (1 interrupts, bounces included)
B1 pressed, 2 times (3 interrupts, bounces included)
```

- Each press toggles LD2 once, even when the contacts bounce and cause several interrupts. A binary semaphore holds at most one "give", and the task throws away the rest after 50 ms.
- The external LED toggles every 500 ms, driven by TIM2 through the timer task.

In the debugger, compare `button_interrupts` with `presses`, and watch `timer_wakeups` rise by 10 per second.

## Build and Flash

The FreeRTOS kernel is a git submodule. Fetch it once after cloning:

```bash
git submodule update --init
```

```bash
make          # build build/rtos_semaphore.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md), the FreeRTOS configuration in [freertos/](../freertos/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
