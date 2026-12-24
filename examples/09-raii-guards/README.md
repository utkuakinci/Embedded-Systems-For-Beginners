# C++: RAII Guards

Two small **guard** classes whose destructors undo what their constructors did:

- `ChipSelect` pulls the SPI chip-select line low, and raises it again when the function ends, even through an early `return`.
- `CriticalSection` switches interrupts off, and restores them when the block ends. It protects the reading of a 64-bit counter that an interrupt updates.

It belongs to the lesson [RAII](../../09-embedded-cpp/raii.md).

## Wiring

Connect **D11** (PA7, MOSI) to **D12** (PA6, MISO) with a jumper wire, as in the [SPI loopback example](../07-spi-loopback/README.md).

## Try It

Add these to **Live Expressions**:

| Variable | With the jumper | Without the jumper |
|----------|-----------------|--------------------|
| `goodBlocks` | Rises by 10 per second | Stays |
| `badBlocks` | Stays 0 | Rises by 10 per second |
| `csLowCount`, `csHighCount` | Always equal | Always equal, although every transfer returns early |
| `secondsSinceReset` | Counts seconds | Counts seconds |

Pull the jumper out while the program runs: the blocks become bad, and the function leaves at the first wrong byte. The chip-select counters still match. That is the point of RAII: the cleanup can't be forgotten.

## Build and Flash

```bash
make          # build build/raii_guards.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
