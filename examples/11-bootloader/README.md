# Bootloader: Update Over UART

A small bootloader in flash sectors 0 and 1. It uses about 2 KB of the 32 KB reserved for it (measured by CI: 2152 bytes). After every reset it decides:

- **B1 not pressed, and a valid application in flash:** start the application at once.
- **B1 held during reset, or no valid application:** switch LD2 on and wait for new firmware on USART2 (the ST-LINK's COM port).

A Python script on the PC sends the firmware in 256-byte blocks. The bootloader erases the application sectors, programs each block, checks a CRC-32, and starts the new application. If anything goes wrong, the board stays in the bootloader instead of starting half a program.

It belongs to the lesson [Bootloaders](../../11-advanced/bootloader.md). The application it loads is [11-bootloader-app](../11-bootloader-app/README.md).

## Flash Layout

```text
0x08000000 ┌────────────────────────┐
           │ bootloader (32 KB)     │  sectors 0-1, bootloader.ld
0x08008000 ├────────────────────────┤
           │ application (480 KB)   │  sectors 2-7, ../11-bootloader-app/app.ld
0x08080000 └────────────────────────┘
```

## Wiring

None. Everything goes through the USB cable.

## Try It

You need Python 3 and pyserial (`pip install pyserial`).

1. Erase the whole flash, so that no old program is left behind, then flash the bootloader:

   ```bash
   STM32_Programmer_CLI -c port=SWD -e all
   make flash
   ```
2. Open a serial terminal at 115200 baud and press reset (B2):

   ```text
   bootloader: no valid application, waiting for firmware
   ```

   LD2 is on. Close the terminal: the script needs the COM port.
3. Build the application: `make` in [11-bootloader-app](../11-bootloader-app/README.md).
4. Send it (use your COM port):

   ```bash
   python tools/upload.py COM5 ../11-bootloader-app/build/bootloader_app.bin
   ```

   ```text
   ../11-bootloader-app/build/bootloader_app.bin: 1234 bytes, CRC-32 0x...
   Erasing... done
   Programming... 100 %
   Done. The board says:
   D
   bootloader: update done, starting the application
   ```

   LD2 starts blinking: the application is running.
5. Press reset (B2). The bootloader starts the application at once, and you don't notice the bootloader at all.
6. To update again, hold **B1** while you press and release **B2**. LD2 stays on: the bootloader is waiting.

> 💡 Pull the USB cable while the script is programming, then plug it in again. The board stays in the bootloader (LD2 on, "no valid application"), because the first word of the application is programmed last. Send the firmware again.

The answers of the bootloader, one byte each:

| Byte | Meaning |
|------|---------|
| `R` | The sectors are erased. Send the data. |
| `K` | Block programmed. Send the next one. |
| `D` | Done. The CRC is correct, and the application starts. |
| `S`, `E`, `P`, `T`, `C`, `V` | Failed: wrong size, erase error, program error, timeout, CRC wrong, read-back wrong |

## Build and Flash

```bash
make          # build build/bootloader.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code is shared by all examples in [common/](../common/README.md). The linker script is the shared one with a smaller flash region, so the linker stops if the bootloader ever grows past 32 KB.

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
