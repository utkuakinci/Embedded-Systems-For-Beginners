# Debouncing

Counts presses of **B1** twice: without debouncing (`raw_presses`) and with a 20 ms software debounce (`debounced_presses`). Each debounced press toggles **LD2**. The 1 ms time base is the SysTick timer, polled through its `COUNTFLAG` bit.

It belongs to the lesson [Debouncing](../../04-gpio-and-interrupts/debouncing.md).

## Try It

No wiring is needed. Start the program with the debugger and watch both counters in **Live Expressions** while you press B1. To see more bounce, use an external button between a pin and GND, as described in the lesson.

## Build and Flash

```bash
make          # build build/debounce.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
