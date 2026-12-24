# DMA: ADC Sampling

Samples a potentiometer on **A0** and the internal reference **VREFINT** 1000 times per second. The CPU starts nothing and copies nothing: **TIM2** starts each scan, **ADC1** converts both channels, and **DMA2 Stream 0** writes the results into an array in circular mode. The CPU is interrupted only when half of the array is full, about 31 times per second instead of 2000.

The main loop averages the half that is full while the DMA fills the other half, and prints the result twice a second.

It belongs to the lesson [DMA](../../11-advanced/dma.md).

## Wiring

The same as [06-adc-potentiometer](../06-adc-potentiometer/README.md):

| Potentiometer pin | Nucleo |
|-------------------|--------|
| One outer pin | 3V3 (CN6) |
| Middle pin (wiper) | A0 (PA0, CN8) |
| Other outer pin | GND |

## Try It

1. Flash the program and open a serial terminal at 115200 baud (the ST-LINK's COM port).
2. Turn the potentiometer. Twice a second you see a line like this one:

   ```text
   A0 = 1650 mV   VDDA = 3300 mV   DMA interrupts = 1234   missed = 0
   ```

   - **A0** follows the potentiometer and is steadier than in module 06, because it is an average of 32 samples.
   - **VDDA** should be close to 3300.
   - **DMA interrupts** grows by about 31 every second.
   - **missed** should stay 0. It counts the halves that filled up before the main loop had finished with them.

3. In the debugger, pause the program and look at `samples`: even elements are A0, odd elements are VREFINT.

> 💡 Make the main loop too slow: after `blocks++`, add an empty loop such as `for (volatile uint32_t i = 0; i < 200000U; i++) {}` and make it longer until `missed` starts to grow. The DMA fills one half every 32 ms. A main loop that needs longer can't keep up.

## Build and Flash

```bash
make          # build build/dma_adc.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
