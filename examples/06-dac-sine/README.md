# DAC: Sine Wave

Generates a 1 Hz sine wave on **A2** (PA4) with DAC channel 1. TIM6 sets the pace: its interrupt writes the next of 50 table values to the DAC. While **B1** is held, the sine has 10 Hz.

It belongs to the lesson [DAC](../../06-analog/dac.md).

## Wiring

For the loopback measurement, connect **A2** to **A0** with a jumper wire. Both are on the Arduino header CN8.

## Try It

Add `dac_value` and `adc_value` to **Live Expressions**. Both rise and fall once per second, and stay within a few counts of each other: the ADC measures what the DAC produces.

Other ways to see the sine:

- A **multimeter** on A2 (against GND) shows the voltage swinging between about 0.2 V and 3.1 V once per second.
- An **oscilloscope** shows the small steps. Hold B1 to see 10 Hz.

## Build and Flash

```bash
make          # build build/dac_sine.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
