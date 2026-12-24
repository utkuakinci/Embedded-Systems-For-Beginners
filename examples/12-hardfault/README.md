# HardFault: Crash and Investigate

Crashes the CPU on purpose, in four different ways, and prints the evidence: the address of the faulting instruction, where it was called from, and the fault status registers that say what went wrong.

It belongs to the lesson [HardFaults](../../12-debugging/hardfault.md).

## Wiring

None.

## Try It

1. Flash the program, open a serial terminal at 115200 baud, and press reset (B2):

   ```text
   HardFault demo. Type a digit:
     1 = read from no memory
     2 = write to no memory
     3 = divide by zero
     4 = call without the Thumb bit
   ```

2. Type `1`. The board crashes, LD2 blinks fast, and the terminal shows something like:

   ```text
   *** HardFault ***
   PC    = 0x080002A4
   LR    = 0x0800041B
   CFSR  = 0x00008200
   HFSR  = 0x40000000
   BFAR  = 0x30000000
     bus fault, precise: PC is the faulting instruction
     HFSR.FORCED: escalated from a bus, usage or memory fault
   ```

   Your addresses will differ.

3. Find the line. In this folder, after `make`:

   ```bash
   arm-none-eabi-addr2line -e build/hardfault.elf -f 0x080002A4
   ```

   It prints the function and the line of `main.c`. Do the same with LR to see the caller.

4. Press reset and try `2`, `3`, and `4`. Compare the CFSR bits:

   | Key | Expected CFSR bits | PC points to |
   |-----|--------------------|--------------|
   | 1 | `PRECISERR`, `BFARVALID`, BFAR = 0x30000000 | the load instruction |
   | 2 | `IMPRECISERR`, no valid BFAR | a few instructions after the store |
   | 3 | `DIVBYZERO` | the divide instruction |
   | 4 | `INVSTATE` | `target()`, the function it tried to call |

In the debugger, the struct `crash` holds the same values. With the program stopped in `fault_report()`, the call stack view usually can't go further back by itself: use the stacked PC and LR.

## Build and Flash

```bash
make          # build build/hardfault.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
