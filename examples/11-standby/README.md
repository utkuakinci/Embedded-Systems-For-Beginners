# Low Power: Standby Mode

Standby is the deepest sleep: almost the whole chip is switched off, and waking up is a **reset**. This example shows what survives it. After each start, it prints why it started and two counters:

- one in an **RTC backup register**, which keeps its value in Standby mode
- one in **normal RAM**, which is lost every time

LD2 is on for 2 seconds, then the board goes to Standby for about 10 seconds.

It belongs to the lesson [Low-Power Modes](../../11-advanced/low-power.md).

## Wiring

None. Optional: a jumper wire to wake the board from **A0** (see step 3).

## Try It

1. Flash the program, open a serial terminal at 115200 baud, and press reset (B2):

   ```text
   Started: power-on or reset button
     starts counted in RTC_BKP0R: 1
     starts counted in RAM:       1
   Standby for about 10 s. Press and release B1 to wake up sooner.
   ```

2. Wait about 10 seconds. The RTC wakes the board, and it starts from the beginning:

   ```text
   Started: woke up from Standby
     starts counted in RTC_BKP0R: 2
     starts counted in RAM:       1
   ```

   The backup register counts on. The RAM counter is always 1, because RAM was switched off.

3. Other ways to wake it up:
   - Press and release **B1**. Releasing it makes PC13 rise, and PC13 is a wakeup pin.
   - Touch **A0** with a wire connected to **3V3**. PA0 is the other wakeup pin.
   - Press **B2**. The first line then says `power-on or reset button`, but the backup counter still counts on.
4. Unplug the USB cable and plug it in again. Both counters start again at 1: the backup domain lost its power too. On the Nucleo, VBAT is connected to VDD through solder bridge SB45 (UM1724, Table 10), so there is no separate battery to keep it alive.

> 💡 To measure the current in Standby mode, use jumper JP6 as in [11-sleep-stop](../11-sleep-stop/README.md). DS10693 (Table 28) gives a few microamps typical, so you need the µA range of your meter.

> ⚠️ The debugger can't stay connected through Standby mode, because the debug logic is switched off too. If flashing fails, hold B2 while you start flashing, or use STM32CubeProgrammer's **Under reset** mode.

## Build and Flash

```bash
make          # build build/standby.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
