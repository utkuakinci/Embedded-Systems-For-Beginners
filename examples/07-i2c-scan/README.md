# I2C: Bus Scanner

Calls every I2C address from `0x08` to `0x77` and prints those that answer to the serial terminal. It is the first thing to run when you connect a new I2C module: if its address shows up, the wiring and the pull-up resistors are fine.

It belongs to the lesson [I2C](../../07-communication/i2c.md).

## Wiring

Any I2C module that runs on **3.3 V** works, for example a temperature, pressure, or motion sensor board.

| Module pin | Nucleo |
|------------|--------|
| VCC (or VIN) | 3V3 (CN6) |
| GND | GND |
| SDA | D14 (PB9, CN5) |
| SCL | D15 (PB8, CN5) |

Most modules have their own pull-up resistors. Without a module, the program still runs and finds nothing.

> ⚠️ The program also enables the STM32's internal pull-ups, but they are weak: about 40 kΩ (DS10693, Table 56). For bare chips without a module board, add **4.7 kΩ** from SDA and from SCL to 3.3 V.

## Try It

Open a serial terminal at **115200 baud**, as in the [UART echo example](../07-uart-echo/README.md), and press reset (B2):

```text
Scanning I2C1 (SCL = D15, SDA = D14)...
  found a device at 0x68
1 device(s) found. Press B1 to scan again.
```

The address depends on the module: its datasheet or the text printed on the board tells you which to expect. Press **B1** to scan again after changing the wiring. Turn the power off before you plug in a module.

In the debugger, `device_count` and `found` hold the same results.

| Output | Meaning |
|--------|---------|
| The expected address appears | Wiring, power, and pull-ups are fine |
| `0 device(s) found` | No module, SDA and SCL swapped, no power, or wrong voltage |
| `The bus is busy` | A line is held low: no pull-ups, or a short to GND |

## Build and Flash

```bash
make          # build build/i2c_scan.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
