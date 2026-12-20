# Watchdog

The independent watchdog (**IWDG**) resets the chip when the program stops refreshing it. Pressing **B1** simulates a bug: the program gets stuck in an endless loop, and about one second later the watchdog restarts it.

It belongs to the lesson [Watchdog](../../05-timers-and-pwm/watchdog.md).

## Try It

No wiring is needed.

1. After flashing, LD2 blinks slowly (250 ms on, 250 ms off).
2. Press B1. LD2 stops blinking: the program is stuck.
3. About one second later, the watchdog resets the chip. LD2 flashes quickly 10 times to show that the reset came from the watchdog, then blinks slowly again.

Pressing the black reset button **B2** instead doesn't make LD2 flash quickly: the program can tell the two causes apart.

> ⚠️ Once started, the watchdog can't be stopped until the next reset. The example sets `DBG_IWDG_STOP` so that it pauses while the debugger halts the CPU. Without that, every breakpoint would end in a reset.

## Build and Flash

```bash
make          # build build/watchdog.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
