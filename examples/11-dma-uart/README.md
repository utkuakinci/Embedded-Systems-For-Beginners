# DMA: UART Receive and Send

Talks to a serial terminal through the ST-LINK's virtual COM port, like [07-uart-echo](../07-uart-echo/README.md), but without an interrupt for every byte:

- **Receiving:** DMA1 Stream 5 writes every byte into a 64-byte ring buffer in circular mode. The CPU hears about new data only when the line goes quiet (**IDLE line** interrupt) or when half of the buffer is full.
- **Sending:** the CPU fills a buffer and starts DMA1 Stream 6. The DMA feeds the UART byte by byte, and an interrupt says when it has finished.

The board answers every burst of characters with its length and an upper-case copy.

It belongs to the lesson [DMA](../../11-advanced/dma.md).

## Wiring

None. USART2 (PA2 and PA3) is connected to the ST-LINK.

## Try It

1. Flash the program and open a serial terminal at 115200 baud (the ST-LINK's COM port). Press reset (B2):

   ```text
   DMA + UART: type or paste something.
   ```

2. Type a key, for example `a`. The answer is `got 1: A`. Each key is its own burst, because the line goes quiet after it.
3. Paste a whole sentence into the terminal, for example `hello dma`. One answer comes back for the whole sentence: `got 9: HELLO DMA`.

In the debugger, compare the counters:

| Variable | Counts |
|----------|--------|
| `bytes_received` | all bytes |
| `idle_events` | bursts (pauses on the line) |
| `half_events`, `full_events` | how often the DMA filled half or all of `rx_buffer` |

With 07-uart-echo, the CPU was interrupted once per byte. Here it is interrupted about once per burst.

> 💡 Paste a text longer than 64 characters. The answer comes in several pieces, because the half-transfer and transfer-complete events also wake the main loop. If the main loop is busy for too long, the DMA wraps around and writes over bytes that were not read yet, and nothing warns you. Make the ring buffer bigger than everything that can arrive while the program is busy.

## Build and Flash

```bash
make          # build build/dma_uart.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
