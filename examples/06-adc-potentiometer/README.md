# ADC: Potentiometer

Reads a potentiometer on **A0** with ADC1. The value controls the brightness of **LD2**, and the debugger shows it as a raw number and in millivolts. Once per second, the program also measures the real analog supply voltage with the internal reference VREFINT.

It belongs to the lesson [ADC](../../06-analog/adc.md).

## Wiring

| Potentiometer pin | Nucleo |
|-------------------|--------|
| One outer pin | 3V3 (CN6) |
| Middle pin (wiper) | A0 (PA0, CN8) |
| Other outer pin | GND |

Any potentiometer from 1 kΩ to 10 kΩ works.

## Try It

Turn the potentiometer: LD2 changes its brightness. Add `raw`, `millivolts`, and `vdda_mv` to **Live Expressions**:

| Position | `raw` | `millivolts` |
|----------|-------|--------------|
| Fully to the GND side | close to 0 | close to 0 |
| Middle | about 2048 | about 1650 |
| Fully to the 3V3 side | close to 4095 | close to `vdda_mv` |

`vdda_mv` should be close to 3300.

## Build and Flash

```bash
make          # build build/adc_potentiometer.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
