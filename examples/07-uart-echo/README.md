# UART: Echo

Talks to a serial terminal on your PC through the ST-LINK's **virtual COM port**: no extra wires, only the USB cable. The board greets you, sends back every character you type, and switches **LD2** with `1` and `0`.

It belongs to the lesson [UART](../../07-communication/uart.md).

## Wiring

None. USART2 (PA2 and PA3) is connected to the ST-LINK on the board, and the ST-LINK shows it to the PC as a serial port.

## Try It

1. Flash the program and open a serial terminal (see [Installation](../../03-toolchain-and-setup/installation.md#step-4-a-serial-terminal)):
   - **Port:** the ST-LINK's COM port (`COMx` on Windows, `/dev/ttyACM0` on Linux, `/dev/cu.usbmodem…` on macOS)
   - **Settings:** 115200 baud, 8 data bits, no parity, 1 stop bit, no flow control
2. Press the black reset button **B2**. The terminal shows:

   ```text
   Hello from the Nucleo-F446RE!
   Type something. 1 = LED on, 0 = LED off.
   >
   ```

3. Type: each character appears because the board sends it back. Press `1` and `0` to switch LD2.

In the debugger, `received` counts the bytes. `overruns` and `dropped` should stay 0.

> 💡 Set the terminal to 9600 baud and press reset again: the greeting turns into strange characters. That is what a wrong baud rate looks like.

## Build and Flash

```bash
make          # build build/uart_echo.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
