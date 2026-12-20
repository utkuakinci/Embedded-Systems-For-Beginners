# SPI: Loopback

Sends four bytes out of **MOSI** and reads what arrives on **MISO** at the same time. With a jumper wire from MOSI to MISO, every byte comes back unchanged, which proves that the SPI is set up correctly before you connect a real device.

It belongs to the lesson [SPI](../../07-communication/spi.md).

## Wiring

Connect **D11** (PA7, MOSI) to **D12** (PA6, MISO) with a jumper wire. Both are on the Arduino header CN5.

| Signal | Pin | Arduino name |
|--------|-----|--------------|
| SCK | PA5 | D13 |
| MISO | PA6 | D12 |
| MOSI | PA7 | D11 |
| CS | PB6 | D10 |

SCK shares PA5 with LD2. The clock runs for only 32 µs per second, so you won't see the LED light up.

## Try It

Open a serial terminal at **115200 baud**, as in the [UART echo example](../07-uart-echo/README.md). Once per second:

```text
sent 55 AA 0F 03 | received 55 AA 0F 03 | OK
```

Pull out the jumper wire:

```text
sent 55 AA 0F 04 | received FF FF FF FF | different
```

MISO is now connected to nothing. The program enables its pull-up resistor, so every bit reads 1.

In the debugger, `transfers` counts the transfers, and `mismatches` counts those where something came back different.

## Build and Flash

```bash
make          # build build/spi_loopback.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
