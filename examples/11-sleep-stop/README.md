# Low Power: Sleep and Stop Mode

The board spends almost all of its time asleep. The **RTC wakeup timer** wakes it about every 2 seconds. It flashes **LD2**, prints a line, and goes back to sleep. **B1** also wakes it and switches between two depths of sleep:

- **Stop mode** (the default): all fast clocks are off. Only the RTC, clocked by the slow internal LSI oscillator, keeps running.
- **Sleep mode**: only the CPU stops. The clocks keep running, so it uses much more current.

It belongs to the lesson [Low-Power Modes](../../11-advanced/low-power.md).

## Wiring

None for the program. To measure the current, you need a multimeter (see below).

## Try It

1. Flash the program, open a serial terminal at 115200 baud, and press reset (B2):

   ```text
   Low power: the RTC wakes the board about every 2 s. B1 = switch Sleep/Stop.
   wakeup 1 by reset, now going to STOP
   wakeup 2 by RTC, now going to STOP
   wakeup 3 by RTC, now going to STOP
   ```

2. Press B1. The board wakes at once, and the next line says `by B1, now going to SLEEP`. Press it again to go back to Stop mode.

The time between two lines is about 2 s, but not exactly: the LSI runs at 17 to 47 kHz (DS10693, Table 42), so the period can be anywhere from about 1.4 s to 3.8 s on your board.

### Measure the current

1. Unplug the USB cable.
2. Remove jumper **JP6 (IDD)** and connect a multimeter, set to the mA range, to its two pins (UM1724, section 7.8). Without the meter, the MCU has no power.
3. Plug the USB cable back in. Read the current in each mode, between the flashes of LD2:

| Mode | What you should see |
|------|---------------------|
| Stop | a fraction of a milliamp (DS10693, Table 27: 0.12 mA typical with the low-power regulator and the flash in deep power-down, as in this program, all oscillators off. The LSI and RTC add a little) |
| Sleep | several milliamps |
| Awake, LD2 on | the most: the LED alone uses more than the MCU |

> ⚠️ Put JP6 back when you are done. Without it (and without a meter), the MCU isn't powered.

> 💡 The debugger loses the connection in Stop mode, and STM32CubeIDE reports an error. That is expected. To debug, set `KEEP_DEBUGGER` to 1 in `main.c`: the debug clocks then keep running, and so does a lot of the current.

## Build and Flash

```bash
make          # build build/sleep_stop.elf
make flash    # flash with STM32CubeProgrammer
```

If flashing fails because the board is in Stop mode, hold the reset button B2, start flashing, and release B2 when the programmer says it is connecting. Or set STM32CubeProgrammer's mode to **Under reset**.

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
