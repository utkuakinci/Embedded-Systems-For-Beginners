# CAN: Loopback

Sends CAN messages and receives them again on the same board, with **no transceiver and no wires**. CAN1 runs in *loopback + silent* mode: the transmitter is connected to the receiver inside the chip. It is the safest way to learn the registers before you build a real bus.

It belongs to the lesson [CAN Bus](../../07-communication/can.md).

## Wiring

None. In loopback + silent mode, the CAN1 pins are not used (RM0390, section 30.5.3).

## Try It

Open a serial terminal at **115200 baud**, as in the [UART echo example](../07-uart-echo/README.md), and press reset (B2):

```text
CAN1 loopback test, 500 kbit/s
sent ID 0x100
  received ID 0x100, data: 00 00
sent ID 0x200
  received ID 0x200, data: 01 00
sent ID 0x100
  received ID 0x100, data: 02 00
```

The two data bytes are a counter, the lower byte first.

In the debugger, `sent_count` and `received_count` should rise together. `last_id` and `last_data` show the newest message.

| Output | Meaning |
|--------|---------|
| `CAN1 did not finish its initialization` | The clock (`CAN1EN`) is off, or the mode change never completed |
| `sent` lines, but no `received` lines | No active filter lets the message through |

## Build and Flash

```bash
make          # build build/can_loopback.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
