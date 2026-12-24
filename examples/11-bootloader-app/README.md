# Bootloader: The Application

The application that [11-bootloader](../11-bootloader/README.md) loads. It prints a greeting and blinks **LD2** at 2 Hz from the SysTick interrupt.

It is an ordinary program with one difference: [app.ld](app.ld) links it to **0x08008000** (flash sector 2) instead of 0x08000000, because the bootloader occupies sectors 0 and 1. Its vector table moves along with it, and the bootloader points **VTOR** at it before the jump. The blinking LED shows that this worked: the SysTick interrupt finds `SysTick_Handler` in the application's vector table.

It belongs to the lesson [Bootloaders](../../11-advanced/bootloader.md).

## Wiring

None.

## Try It

This program can't run on its own: after reset, the MCU starts whatever is at 0x08000000, and that must be the bootloader.

1. Build it: `make`.
2. Send `build/bootloader_app.bin` with the bootloader, as described in [11-bootloader](../11-bootloader/README.md#try-it).
3. The terminal shows:

   ```text
   Hello from the application at 0x08008000!
   ```

   LD2 blinks twice a second.

> 💡 Comment out the line `SCB_VTOR = APP_ADDRESS;` here **and** in the bootloader's `start_app()`, flash the bootloader again (`make flash` in its folder) and send the application again. The greeting still appears, but LD2 doesn't blink: the first SysTick interrupt jumps through the bootloader's vector table into its `Default_Handler`, an endless loop.

## Build

```bash
make          # build build/bootloader_app.elf and build/bootloader_app.bin
```

The `.bin` file is what the bootloader needs: the raw bytes, starting with the vector table at 0x08008000.

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
