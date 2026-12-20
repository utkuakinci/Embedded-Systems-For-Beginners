# Button Interrupt

The main loop blinks **LD2**. Each press of **B1** triggers the EXTI line 13 interrupt, and `EXTI15_10_IRQHandler` switches between slow and fast blinking.

It belongs to the lesson [Button Interrupt](../../04-gpio-and-interrupts/interrupts.md).

## Try It

No wiring is needed. Press B1: the blinking changes speed at once, even in the middle of a delay.

## Build and Flash

```bash
make          # build build/button_interrupt.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
