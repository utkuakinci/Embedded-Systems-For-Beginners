# Flashing the Board

**Flashing** means writing your firmware into the chip's flash memory. The Nucleo board does this through its built-in **ST-LINK**, which also lets you debug: stop the program, step through it, and read variables and registers. This lesson shows the ways to flash, what happens during flashing, and how to recover when the board stops responding.

## Topics Covered

- The ST-LINK and SWD
- Flashing from the IDE and the command line
- Erase, write, and verify
- What to try when flashing fails

## In Simple Terms

Flashing is **replacing the cookbook** in the food truck. The old one is taken out (**erase**), the new one is put in (**write**), and someone compares it with the original (**verify**). After a reset, the cook opens the new book on page one.

**Example:** unplug the board and plug it in again, and the new program still runs, because the cookbook stays in the truck.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | Both **CN2** jumpers fitted (the default) |
| USB Mini-B data cable | Into **CN1** |

---

## The ST-LINK and SWD

The top part of the Nucleo board is a separate small board with its own microcontroller: the **ST-LINK/V2-1**. On the USB side it talks to your computer. On the other side, it talks to the STM32F446RE through **SWD** (Serial Wire Debug), a two-wire debug interface built into every Cortex-M.

```mermaid
flowchart LR
    PC["Computer<br/>CubeIDE / CubeProgrammer"] -- USB --> ST["ST-LINK/V2-1<br/>(top of the board)"]
    ST -- "SWDIO (PA13)<br/>SWCLK (PA14)<br/>NRST" --> MCU["STM32F446RE"]
    MCU -- "USART2<br/>(PA2, PA3)" --> ST
```

| Signal | Pin | Purpose |
|--------|-----|---------|
| SWDIO | PA13 | Data, in both directions |
| SWCLK | PA14 | Clock, from the ST-LINK |
| NRST | NRST | Lets the ST-LINK reset the chip |
| SWO | PB3 | Optional trace output, for printing debug messages |

Through SWD, the ST-LINK can stop the CPU, read and write any address (including registers and RAM), and run the chip's flash programming sequence. That is why one cable does flashing, debugging, and, through USART2, a serial port.

> ⚠️ PA13 and PA14 belong to SWD after reset. If your program configures them as normal GPIO pins, the ST-LINK loses contact with the chip as soon as the program runs. See [connect under reset](#the-board-doesnt-respond-anymore) below.

The **CN2** jumpers connect the ST-LINK to the STM32 on the board. Remove them only if you want to use the ST-LINK to program another board through connector **CN4** (UM1724, section 7.4).

---

## Four Ways to Flash

| Way | You give it | Good for |
|-----|-------------|----------|
| **CubeIDE** (*Run* or *Debug*) | The project. It builds and flashes the `.elf` | Everyday work |
| **CubeProgrammer** (window) | A `.elf`, `.hex`, or `.bin` file | Flashing a file you received, reading memory, option bytes |
| **CubeProgrammer CLI** (`STM32_Programmer_CLI`) | A file, on the command line | Makefiles, scripts, CI |
| **Drag and drop** to the Nucleo USB drive | A `.bin` or `.hex` file | Quick tests without any software |

### From CubeIDE

| Button | What it does |
|--------|--------------|
| 🔨 **Build** | Only builds |
| ▶️ **Run** | Builds, flashes, and starts the program |
| 🐞 **Debug** | Builds, flashes, and stops at the first line of `main()`, so you can step through the code |

The first time, CubeIDE asks for a **launch configuration**. The defaults (ST-LINK, SWD) are right for the Nucleo board. The *Console* view then shows the progress, ending with a message that the download was verified.

### From the command line

```bash
STM32_Programmer_CLI -c port=SWD -w build/blink.elf -v -rst
```

| Option | Meaning |
|--------|---------|
| `-c port=SWD` | Connect through SWD |
| `-w build/blink.elf` | Write this file. An `.elf` or `.hex` file contains its own addresses |
| `-v` | Verify: read the flash back and compare it with the file |
| `-rst` | Reset the chip afterwards, so the new program starts |

A `.bin` file has no addresses, so you must give the start of flash:

```bash
STM32_Programmer_CLI -c port=SWD -w build/blink.bin 0x08000000 -v -rst
```

Other useful commands:

```bash
STM32_Programmer_CLI -l                    # list connected ST-LINKs
STM32_Programmer_CLI -c port=SWD -e all    # erase the whole flash
```

The [bare-metal example](../examples/03-blink-bare-metal/README.md) runs the first command for you with `make flash`.

### Drag and drop

When the board is connected, a USB drive appears, with a name like `NODE_F446RE`. Copy a `.bin` file onto it: LD1 blinks while the ST-LINK flashes it, and the drive reconnects when it is done. You can't debug this way, and you can't see errors easily, so the other ways are better for regular work.

---

## Erase, Write, and Verify

Flash memory has a property that RAM doesn't: **a write can only change bits from 1 to 0.** Only an **erase** sets bits back to 1, and it works on a whole **sector** at a time. On the STM32F446RE the 512 KB of flash is divided into 8 sectors (RM0390, section 3.3):

| Sector | Address | Size |
|--------|---------|------|
| 0 - 3 | `0x0800 0000` - `0x0800 FFFF` | 16 KB each |
| 4 | `0x0801 0000` - `0x0801 FFFF` | 64 KB |
| 5 - 7 | `0x0802 0000` - `0x0807 FFFF` | 128 KB each |

So flashing always has the same steps:

| Step | What happens |
|------|--------------|
| 1. **Erase** | The sectors that the new program needs are erased. All their bytes become `0xFF` |
| 2. **Write** | The new bytes are programmed |
| 3. **Verify** | The flash is read back and compared with the file |
| 4. **Reset** | The CPU starts again from the [vector table](startup-and-linker-script.md#the-vector-table) |

> 💡 Erased flash reads as `0xFF`, not as `0x00`. When you look at an empty area of flash in CubeProgrammer, you see `FFFFFFFF`.

Each sector can be erased about 10 000 times (DS10693, flash endurance). For flashing during development, that is more than enough: even 50 flashes a day would last over six months for one sector. It matters when a **program** writes to flash by itself, for example to store settings.

---

## What to Try When Flashing Fails

### Quick checks

| Message or symptom | Check |
|--------------------|-------|
| `No debug probe detected` | USB cable, driver, or another program is using the ST-LINK. Close the other CubeIDE debug session or CubeProgrammer |
| `No STM32 target found` | The two CN2 jumpers. Then try [connect under reset](#the-board-doesnt-respond-anymore) |
| The file is flashed, but the LED doesn't blink | The program itself. Start it with **Debug** and step through it |
| Flashing worked once, then never again | The program disables SWD, or puts the chip to sleep. Use connect under reset |
| CubeIDE asks to upgrade the ST-LINK firmware | Accept. Old firmware can cause connection errors |
| Flashing fails with an error about protection | Read or write protection is set in the **option bytes** (below) |

### The board doesn't respond anymore

Normally, the ST-LINK connects to the chip while your program runs. If the program reconfigures PA13 and PA14, switches off the debug clock, or puts the CPU into a low-power mode, there is nothing to connect to.

The fix is to connect **under reset**: the ST-LINK holds the chip in reset, connects, and only then releases it. At that moment, your program hasn't run yet, so SWD still works.

- **CubeProgrammer:** set *Mode* to **Under reset**, then click *Connect*. Then erase the chip, or flash a working program.
- **Command line:** `STM32_Programmer_CLI -c port=SWD mode=UR -e all`
- **CubeIDE:** in the debug configuration, *Debugger* tab, set *Reset behaviour* to **Connect under reset**.

If that doesn't work either, hold down the reset button **B2**, start the connection, and release B2 about a second later.

### Option bytes and readout protection

The **option bytes** are a small area of flash with settings for the chip itself, such as **readout protection** (RDP), which stops anyone from reading the program through SWD. CubeProgrammer shows them under **OB**.

| RDP level | Effect |
|-----------|--------|
| Level 0 | No protection. The default |
| Level 1 | Flash can't be read through SWD. Going back to level 0 is possible, but it **erases the whole flash** |
| Level 2 | Permanent. SWD is disabled for good, and the chip can never be debugged again |

> ⚠️ Never set RDP level 2 on your development board. There is no way back.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| CubeIDE and CubeProgrammer fight over the board | Only one program can use the ST-LINK at a time |
| A `.bin` file was flashed, but nothing runs | It was written to address `0x0000 0000` or another wrong address. Use `0x0800 0000` |
| The old program still runs after flashing | The chip wasn't reset. Press B2, or use `-rst` |
| The board can't be reached after a program ran | PA13 or PA14 were reconfigured. Connect under reset |
| The USB drive opens, but copying fails | An antivirus or system setting blocks the virtual drive (UM1724, section 7.4.3) |
| Flashing works, debugging doesn't stop at `main()` | The project was built without debug information (`-g`), or in the *Release* configuration |

---

## Try It Yourself

1. Flash the same program in three ways: from CubeIDE, with CubeProgrammer, and by dragging the `.bin` file to the USB drive.
2. Erase the whole chip with CubeProgrammer. What happens to the factory demo? What do you see at `0x0800 0000` now?
3. Which sectors does the 220-byte bare-metal example occupy? Which sectors would a 100 KB program occupy?
4. Watch LD1 during flashing. Compare its colors with the table in [Installing the Tools](installation.md#step-3-check-the-connection-to-the-board).
5. Open the option bytes in CubeProgrammer, and find the current RDP level. **Don't change it.**

---

⬅️ [Previous: Startup Code & Linker Script](startup-and-linker-script.md) | [⬆️ Toolchain & Setup](README.md) | [Next: Your First LED](first-led.md) ➡️
