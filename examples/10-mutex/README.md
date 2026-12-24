# FreeRTOS: Mutex

Two tasks with the same priority print lines to the same UART. A **mutex** makes sure that each line is finished before the other task starts its own. Hold **B1**, and the tasks skip the mutex: their letters get mixed up.

It belongs to the lesson [Mutexes](../../10-rtos/mutexes.md).

## Wiring

None.

## Try It

Open a serial terminal at **115200 baud** and press reset (B2). The lines stay clean:

```text
AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA
bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb
AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA
bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb
```

Hold **B1**. Now the tasks cut into each other's lines whenever FreeRTOS switches between them, which happens every millisecond:

```text
AAAAAAAAAAAAbbbbbbbbbbbbAAAAAAAAAAAAbbbbbbbbbbbb...
```

The exact pattern varies. Release B1: clean lines again.

In the debugger, `waited_for_mutex` counts how often a task found the mutex taken by the other one and had to wait.

## Build and Flash

The FreeRTOS kernel is a git submodule. Fetch it once after cloning:

```bash
git submodule update --init
```

```bash
make          # build build/rtos_mutex.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md), the FreeRTOS configuration in [freertos/](../freertos/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
