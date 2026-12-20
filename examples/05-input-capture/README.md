# Input Capture

The board measures a signal that it generates itself. **TIM2** produces a 100 Hz PWM signal on PA5 (D13), and **TIM3** captures the time of each of its edges on PA6 (D12). The interrupt calculates the period and the high time in microseconds.

It belongs to the lesson [Input Capture](../../05-timers-and-pwm/input-capture.md).

## Wiring

Connect **D13** to **D12** with a jumper wire. They are next to each other on the Arduino header CN5. LD2 is on the same pin, so its brightness follows the duty cycle.

## Try It

Add `period_us`, `high_us`, `capture_count`, and `missed_count` to **Live Expressions**:

| Duty cycle | `period_us` | `high_us` |
|------------|-------------|-----------|
| 25 % (at start) | 10000 | 2500 |
| 50 % (press B1) | 10000 | 5000 |
| 75 % (press B1 again) | 10000 | 7500 |

Allow a difference of one tick. Remove the wire: `capture_count` stops growing, and the last values stay.

> 💡 Both timers count the same clock, so the measurement can't show the clock's own error. A signal from another device would also show the HSI's tolerance of about 1 %.

## Build and Flash

```bash
make          # build build/input_capture.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
