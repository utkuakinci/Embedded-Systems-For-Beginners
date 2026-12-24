#!/usr/bin/env python3
"""Send an application to the UART bootloader of examples/11-bootloader.

    python tools/upload.py COM5 ../11-bootloader-app/build/bootloader_app.bin
    python3 tools/upload.py /dev/ttyACM0 ../11-bootloader-app/build/bootloader_app.bin

Needs pyserial:  pip install pyserial

Before you run it, hold B1, press and release reset (B2), then release B1.
LD2 stays on: the bootloader is waiting.
"""

import struct
import sys
import time
import zlib

import serial  # pyserial

BLOCK_SIZE = 256              # must match BLOCK_SIZE in main.c
ERASE_TIMEOUT = 15.0          # erasing all six application sectors can take about 8 s

ERRORS = {
    b"S": "the size is wrong (empty, larger than 480 KB, or not a multiple of 4)",
    b"E": "erasing the flash failed",
    b"P": "programming the flash failed",
    b"T": "the bootloader waited too long for data",
    b"C": "the CRC is wrong: some bytes were changed on the way",
    b"V": "the data read back from flash is not what was sent",
}


def expect(port, wanted, timeout):
    """Wait for one reply byte. Return normally if it is `wanted`, exit otherwise."""
    port.timeout = timeout
    reply = port.read(1)
    if reply == wanted:
        return
    if not reply:
        sys.exit("\nNo answer from the board. Is the bootloader waiting (LD2 on)?")
    sys.exit(f"\nThe bootloader answered {reply!r}: {ERRORS.get(reply, 'unknown answer')}")


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    port_name, path = sys.argv[1], sys.argv[2]

    with open(path, "rb") as f:
        firmware = f.read()
    firmware += b"\xff" * (-len(firmware) % 4)    # the bootloader programs whole words
    crc = zlib.crc32(firmware)

    print(f"{path}: {len(firmware)} bytes, CRC-32 0x{crc:08X}")

    with serial.Serial(port_name, 115200) as port:
        time.sleep(0.1)
        port.reset_input_buffer()                 # throw away the bootloader's greeting

        port.write(b"BOOT" + struct.pack("<II", len(firmware), crc))
        print("Erasing...", end="", flush=True)
        expect(port, b"R", ERASE_TIMEOUT)
        print(" done")

        for offset in range(0, len(firmware), BLOCK_SIZE):
            port.write(firmware[offset:offset + BLOCK_SIZE])
            expect(port, b"K", 2.0)
            done = min(offset + BLOCK_SIZE, len(firmware))
            print(f"\rProgramming... {done * 100 // len(firmware)} %", end="", flush=True)
        print()

        expect(port, b"D", 2.0)
        print("Done. The board says:")

        port.timeout = 1.0                        # show what the bootloader and the app print
        print(port.read(500).decode("ascii", errors="replace"))


if __name__ == "__main__":
    main()
