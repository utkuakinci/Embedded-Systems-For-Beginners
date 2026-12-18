# GPIO Output

Blinks an external LED on **PA6** (Arduino **D12**) and the on-board LED **LD2** (PA5) in turn, using `MODER`, `OTYPER`, `OSPEEDR`, `PUPDR`, and `BSRR`.

It belongs to the lesson [GPIO Output](../../04-gpio-and-interrupts/gpio-output.md).

## Try It

| Nucleo pin | Connect to |
|------------|------------|
| PA6 (D12) | 330 Ω resistor → LED anode (long leg) |
| GND | LED cathode (short leg) |

The two LEDs blink alternately.

## Build and Flash

```bash
make          # build build/gpio_output.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
