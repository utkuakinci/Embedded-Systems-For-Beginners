# Timing Pins: Measure with a Logic Analyzer

Makes the program's timing visible on two pins, so a logic analyzer or an oscilloscope can measure it:

- **D7 (PA8)** is high while the TIM2 interrupt handler runs. The pulse width is the time the handler takes.
- **D8 (PA9)** toggles in the main loop. Where it stops toggling, the main loop was interrupted.

TIM2 interrupts 1000 times per second. Hold **B1** and the handler does ten times as much work.

It belongs to the lesson [Logic Analyzer](../../12-debugging/logic-analyzer.md).

## Wiring

| Logic analyzer | Nucleo |
|----------------|--------|
| Channel 0 | D7 (PA8, CN9) |
| Channel 1 | D8 (PA9, CN5) |
| GND | GND |

> ⚠️ Connect GND first. Without a common ground, the analyzer shows nonsense.

## Try It

1. Flash the program. Nothing visible happens on the board.
2. Capture at 1 MHz or more, for about 10 ms.
3. On channel 0, you see a short pulse every 1 ms. Measure its width: that is the interrupt's duration.
4. On channel 1, you see fast toggling, with gaps exactly where channel 0 is high.
5. Hold B1 and capture again. The pulses on channel 0 are about ten times longer, and the gaps on channel 1 grow with them.

> 💡 Change `WORK_HEAVY` until the handler takes longer than 1 ms. Channel 0 then stays high almost all the time, channel 1 stops, and `late` starts counting in the debugger. The main loop gets no CPU time at all.

## Build and Flash

```bash
make          # build build/timing_pins.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
