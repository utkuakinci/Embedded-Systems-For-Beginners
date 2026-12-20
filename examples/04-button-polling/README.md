# Button Polling

Switches on the LED **LD2** (PA5) while the user button **B1** (PC13) is pressed, by reading `GPIOC_IDR` in a loop.

It belongs to the lesson [Button Polling](../../04-gpio-and-interrupts/gpio-input.md).

## Try It

No wiring is needed. Hold B1: LD2 is on. Release it: LD2 is off.

## Build and Flash

```bash
make          # build build/button_polling.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
