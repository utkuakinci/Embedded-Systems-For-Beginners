# Timer Interrupt

**TIM2** overflows every 500 ms, and its interrupt toggles **LD2**. The main loop never waits: it only reads **B1** and, while B1 is held, shortens the timer period to 100 ms.

It belongs to the lesson [Timers](../../05-timers-and-pwm/timers.md).

## Try It

No wiring is needed. LD2 blinks once per second (500 ms on, 500 ms off). Hold B1: it blinks five times faster.

In the debugger, add `tick_count` and `loop_count` to **Live Expressions**. `tick_count` grows by 2 per second. `loop_count` grows by millions: the main loop is free all the time.

## Build and Flash

```bash
make          # build build/timer_interrupt.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
