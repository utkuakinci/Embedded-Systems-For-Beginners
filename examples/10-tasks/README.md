# FreeRTOS: Tasks

Four independent tasks, each written as its own endless loop: two blink LEDs at different rates, one prints status information, and one shows what happens when a high-priority task never gives up the CPU.

It belongs to the lessons [What Is an RTOS?](../../10-rtos/rtos-basics.md) and [Tasks](../../10-rtos/tasks.md).

## Wiring

Optional: an LED with a 330 Ω resistor on **D12** (PA6), as in [GPIO Output](../../04-gpio-and-interrupts/gpio-output.md#wiring). Without it, everything else still works.

## Tasks

| Task | Priority | Job |
|------|----------|-----|
| `blink` | 1 | Toggles LD2 every 500 ms with `vTaskDelay()` |
| `pulse` | 1 | Toggles the external LED exactly every 100 ms with `xTaskDelayUntil()` |
| `monitor` | 2 | Every 2 s: uptime, free heap, and how much of each task's stack was never used |
| `hog` | 3 | Checks B1 every 10 ms. While B1 is held, it runs without ever blocking |

## Try It

Open a serial terminal at **115200 baud** and press reset (B2). Every 2 seconds:

```text
uptime 4 s, free heap ... bytes
  blink  : ... bytes of stack never used
  pulse  : ... bytes of stack never used
  monitor: ... bytes of stack never used
  hog    : ... bytes of stack never used
```

The numbers depend on the compiler and its options. Each task's stack is 512 bytes (`monitor`: 1024 bytes): the unused part shows how much room is left. Then **hold B1**:

- Both LEDs freeze, and the terminal goes quiet: `hog` has the highest priority and never blocks, so no task with a lower priority gets the CPU.
- Release B1: everything continues.

## Build and Flash

The FreeRTOS kernel is a git submodule. Fetch it once after cloning:

```bash
git submodule update --init
```

```bash
make          # build build/rtos_tasks.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md), the FreeRTOS configuration in [freertos/](../freertos/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
