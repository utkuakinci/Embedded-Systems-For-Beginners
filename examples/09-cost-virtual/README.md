# C++ Cost: Virtual Function

The same program as [09-cost-plain](../09-cost-plain/README.md), but `Led` implements an abstract `Output` interface, and `blink()` calls `on()` and `off()` through virtual functions.

It belongs to the lesson [What C++ Costs](../../09-embedded-cpp/cost-of-cpp.md).

## Wiring

Optional: the external LED on **D12** (PA6) with a 330 Ω resistor, as in [GPIO Output](../../04-gpio-and-interrupts/gpio-output.md#wiring). Without it, only LD2 blinks, every second time.

## Try It

LD2 and the external LED blink in turn, 200 ms on and 200 ms off.

The interesting part is not on the board but in the build output. Build both examples and compare:

```bash
make -C ../09-cost-plain
make -C ../09-cost-virtual
arm-none-eabi-size ../09-cost-plain/build/cost_plain.elf ../09-cost-virtual/build/cost_virtual.elf
```

Then search the map files (`build/*.map`) for `_ZTV`, the vtables. The lesson explains the difference.

## Build and Flash

```bash
make          # build build/cost_virtual.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
