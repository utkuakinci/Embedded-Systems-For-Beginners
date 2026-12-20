# Filtering

Samples the potentiometer on **A0** once per millisecond and smooths the readings with two software filters: a moving average of 16 samples and an exponential filter. Once per second, it measures how much each signal still jitters.

It belongs to the lesson [Filtering Noisy Signals](../../06-analog/filtering.md).

## Wiring

The same as in [06-adc-potentiometer](../06-adc-potentiometer/README.md): a potentiometer between 3V3 and GND, with its wiper on A0.

## Try It

Add `raw`, `average`, `smoothed`, `raw_pp`, `average_pp`, and `smoothed_pp` to **Live Expressions**.

1. Keep the potentiometer still. `raw_pp` shows how many counts the raw reading jumps within one second. `average_pp` and `smoothed_pp` should be clearly smaller.
2. Turn the potentiometer quickly from one end to the other. The filtered values follow a little later than `raw`.

How large the noise is depends on your wiring: long, loose wires pick up more. Try touching the wires with your hand.

## Build and Flash

```bash
make          # build build/filtering.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
