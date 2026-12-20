# PWM Fade

**LD2** fades in and out. The pin PA5 is driven by the timer channel **TIM2_CH1** at 1 kHz, and the main loop changes the duty cycle step by step.

It belongs to the lesson [PWM](../../05-timers-and-pwm/pwm.md).

## Try It

No wiring is needed. LD2 takes 2 s to go from off to full brightness, and 2 s to go back.

Watch `duty` in **Live Expressions**: it runs from 0 to 1000 and back. Notice that the LED seems to change little in the upper half: the eye isn't linear (see the lesson).

## Build and Flash

```bash
make          # build build/pwm_fade.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
