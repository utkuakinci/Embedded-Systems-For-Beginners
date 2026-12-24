# DMA

Until now, the CPU moved every byte itself. An ADC result arrived, and the CPU read it. A UART byte arrived, and an interrupt fetched it. That works, but at 1000 samples per second or a fast serial link, the CPU spends its time carrying data instead of working with it. The **DMA** (direct memory access) controller is a second bus master that copies data between peripherals and memory on its own. This lesson sets up DMA streams for the ADC and the UART, uses circular mode with half-transfer interrupts, and shows the buffer mistakes that DMA makes easy.

## Topics Covered

- Streams and channels
- Circular mode
- ADC with DMA
- UART with DMA
- Common pitfalls with buffers

## In Simple Terms

DMA is a **kitchen helper who carries boxes**. Without one, the cook walks to the storeroom for every single potato. With one, the cook says "bring 100 potatoes to this table and tell me when you're done" and keeps cooking. Don't use the table until the helper has finished.

**Example:** the helper moves 100 ADC samples into an array, and a single interrupt reports "done" instead of 100 separate ones.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | UART through the ST-LINK |
| Potentiometer | For the ADC example: middle pin on A0, outer pins on 3V3 and GND |

The code in this lesson comes from two examples: [ADC with DMA](../examples/11-dma-adc/README.md) and [UART with DMA](../examples/11-dma-uart/README.md).

---

## What the DMA Does

Without DMA, every piece of data passes through the CPU:

```mermaid
flowchart LR
    ADC -- "interrupt, read DR" --> CPU -- "store" --> RAM
```

With DMA, the peripheral asks the DMA controller directly, and the CPU only hears about it when a whole block is done:

```mermaid
flowchart LR
    ADC -- "DMA request" --> DMA["DMA controller"] -- "write" --> RAM
    DMA -. "interrupt: block done" .-> CPU
```

The DMA controller has its own connections to the bus matrix: one port for memory and one for peripherals (RM0390, 9.2). It moves data **while the CPU runs other code**. The two only compete when they access the same bus at the same moment, and then one waits a few cycles.

DMA can copy in three directions (RM0390, 9.3.2):

| Direction | Example |
|-----------|---------|
| Peripheral to memory | ADC results into an array, received UART bytes into a buffer |
| Memory to peripheral | A text to the UART, a waveform table to the DAC |
| Memory to memory | Copying a large array. Only DMA2 can do this (RM0390, 9.3.7) |

---

## Streams and Channels

The STM32F446 has two DMA controllers, **DMA1** and **DMA2**. Each has **8 streams**, and each stream can serve one of **8 channels** (RM0390, 9.2):

```text
              DMA2
   ┌──────────────────────────────┐
   │ Stream 0 ◄── channel 0: ADC1 │   CHSEL in DMA_S0CR picks one channel
   │          ◄── channel 1: ADC3 │
   │          ◄── channel 2: SPI1_RX
   │          ◄── ...             │
   │ Stream 1                     │
   │ ...                          │
   │ Stream 7                     │
   └──────────────────────────────┘
```

- A **stream** is one transfer engine, with its own addresses, counter, and settings.
- A **channel** is the request line from a peripheral. Each stream listens to only one channel at a time.

Which peripheral is on which stream and channel is fixed in hardware. Look it up in the request mapping tables (RM0390, Table 28 for DMA1 and Table 29 for DMA2). The examples use:

| Request | Controller | Stream | Channel |
|---------|-----------|--------|---------|
| ADC1 | DMA2 | 0 (or 4) | 0 |
| USART2_RX | DMA1 | 5 | 4 |
| USART2_TX | DMA1 | 6 | 4 |

> 💡 Two peripherals that both need DMA can't use the same stream at the same time. When you plan a project, check the tables first: sometimes a peripheral has a second stream to choose from, like ADC1 here.

Each stream has its own interrupt: `DMA2_Stream0_IRQHandler` is at position 56, `DMA1_Stream5_IRQHandler` at 16, and `DMA1_Stream6_IRQHandler` at 17 (RM0390, Table 38).

---

## Configuring a Stream

The registers of stream x start at offset 0x10 + 0x18 × x from the controller's base address (DMA1 at 0x4002 6000, DMA2 at 0x4002 6400). RM0390 section 9.5:

| Register | Offset | Contents |
|----------|--------|----------|
| `DMA_SxCR` | 0x10 + 0x18 × x | Configuration: channel, direction, sizes, modes, interrupts, enable |
| `DMA_SxNDTR` | 0x14 + 0x18 × x | Number of data items. Counts down during the transfer |
| `DMA_SxPAR` | 0x18 + 0x18 × x | Peripheral address, for example `ADC1_DR` |
| `DMA_SxM0AR` | 0x1C + 0x18 × x | Memory address, for example your array |
| `DMA_LISR`, `DMA_HISR` | 0x00, 0x04 | Flags of streams 0-3 and 4-7 |
| `DMA_LIFCR`, `DMA_HIFCR` | 0x08, 0x0C | Write 1 to clear those flags |

The most important bits of `DMA_SxCR` (RM0390, 9.5.5):

| Bits | Name | Meaning |
|------|------|---------|
| 27:25 | `CHSEL` | Channel (request) |
| 17:16 | `PL` | Priority: low, medium, high, very high |
| 14:13 | `MSIZE` | Memory data size: 00 = 8, 01 = 16, 10 = 32 bits |
| 12:11 | `PSIZE` | Peripheral data size |
| 10 | `MINC` | Increment the memory address after each item |
| 9 | `PINC` | Increment the peripheral address (almost always 0) |
| 8 | `CIRC` | Circular mode |
| 7:6 | `DIR` | 00 = peripheral to memory, 01 = memory to peripheral, 10 = memory to memory |
| 4 | `TCIE` | Interrupt when the transfer is complete |
| 3 | `HTIE` | Interrupt when half of it is done |
| 2 | `TEIE` | Interrupt on a transfer error |
| 0 | `EN` | Start the stream |

RM0390 (9.3.18) gives the order, and the examples follow it:

```c
DMA2_S0CR = 0U;                              /* 1. switch the stream off ... */
while ((DMA2_S0CR & 1U) != 0U) {}            /*    ... and wait until it really is off */
DMA2_LIFCR = 0x3DU;                          /*    clear its old flags */

DMA2_S0PAR  = ADC1_DR_ADDRESS;               /* 2. peripheral address */
DMA2_S0M0AR = (uint32_t)samples;             /* 3. memory address */
DMA2_S0NDTR = SCANS * CHANNELS;              /* 4. number of items */
DMA2_S0CR   = (0U << 25) | (2U << 16)        /* 5.-9. channel, priority, ... */
            | (1U << 13) | (1U << 11)        /*       16-bit items on both sides */
            | (1U << 10) | (1U << 8)         /*       MINC, CIRC */
            | (1U << 4) | (1U << 3) | (1U << 2);   /* TCIE, HTIE, TEIE */
DMA2_S0CR  |= 1U;                            /* 10. EN */
```

> ⚠️ `EN` doesn't become 0 at once when you clear it: the stream first finishes the current transfer. Writing the other registers while `EN` still reads 1 has no effect. That is why the loop waits.

**Increment:** `ADC1_DR` is always at the same address, so `PINC = 0`. The array has a new address for each sample, so `MINC = 1`, and the DMA adds the item size (2 bytes here) after each item.

---

## Circular Mode

In **normal mode**, the stream stops when `NDTR` reaches 0. To transfer again, you set it up again. In **circular mode** (`CIRC = 1`), `NDTR` reloads with its first value and the stream starts again at the beginning of the buffer, forever (RM0390, 9.3.9).

That creates a problem: the DMA never stops writing. When can the CPU read the buffer? The answer is the **half-transfer** interrupt:

```text
samples[]:  ┌───────────── first half ─────────────┬──────────── second half ────────────┐
            └──────────────────────────────────────┴─────────────────────────────────────┘

time ──►    DMA fills the first half    │ DMA fills the second half │ DMA fills the first half ...
                                        │                           │
                                HT interrupt:               TC interrupt:
                             CPU reads first half        CPU reads second half
```

- **HT** (half transfer): the first half is full, and the DMA now writes into the second half. The CPU may read the first half.
- **TC** (transfer complete): the second half is full, and the DMA has wrapped around to the first half. The CPU may read the second half.

The CPU always works on the half that the DMA isn't writing. This is often called **double buffering** (the DMA also has a "double-buffer mode" with two separate memory addresses, `DBM`, RM0390 9.3.10, but circular mode with HT and TC is enough for most programs).

The interrupt handler only notes which half is ready. The main loop does the work:

```c
void DMA2_Stream0_IRQHandler(void)
{
    uint32_t flags = DMA2_LISR;

    if ((flags & S0_HTIF) != 0U)
    {
        DMA2_LIFCR = S0_HTIF;                /* clear the flag, or the handler runs again at once */
        ready_half = 0U;
        ready = 1U;
    }
    if ((flags & S0_TCIF) != 0U)
    {
        DMA2_LIFCR = S0_TCIF;
        ready_half = 1U;
        ready = 1U;
    }
}
```

> ⚠️ The main loop has exactly the time of one half to finish: 32 ms in the ADC example. If it needs longer, the DMA writes into the half it is still reading. The example counts this in `blocks_missed`. Make the buffer bigger if the work takes longer.

---

## ADC with DMA

Module 06 started each conversion in software and waited for it. Here, three peripherals work together and the CPU only reads the finished averages:

```mermaid
flowchart LR
    TIM2 -- "TRGO, 1 kHz" --> ADC1["ADC1: A0, then VREFINT"]
    ADC1 -- "DMA request after each conversion" --> DMA2["DMA2 Stream 0"]
    DMA2 -- "128 half-words, circular" --> RAM["samples[]"]
    DMA2 -. "HT / TC interrupt, ~31 per second" .-> CPU
```

1. **TIM2** produces an update event every millisecond and sends it out as its trigger output: `MMS = 010` in `TIM2_CR2` (RM0390, 17.4.2).
2. **ADC1** starts a scan on each rising edge of that trigger: `EXTEN = 01`, `EXTSEL = 0110` (TIM2 TRGO) in `ADC_CR2` (RM0390, 13.13.3). In scan mode (`SCAN = 1` in `ADC_CR1`), it converts the whole sequence: A0, then VREFINT.
3. After **each** conversion, ADC1 sends a DMA request (`DMA = 1` in `ADC_CR2`). The DMA copies `ADC1_DR` into the next array element. The array therefore alternates: `samples[0]` = A0, `samples[1]` = VREFINT, `samples[2]` = A0, and so on.

```c
ADC1_SQR1 = ((CHANNELS - 1U) << 20);         /* L = 1: two conversions per scan */
ADC1_SQR3 = (CH_POT << 0) | (CH_VREFINT << 5);
ADC1_CR1  = (1U << 8);                       /* SCAN */
ADC1_CR2  = (1U << 28) | (6U << 24)          /* start on a rising edge of TIM2 TRGO */
          | (1U << 9)                        /* DDS: keep requesting after the last item */
          | (1U << 8)                        /* DMA */
          | (1U << 0);                       /* ADON */
```

**DDS** matters for circular mode. With `DDS = 0`, the ADC stops sending requests once `NDTR` reaches 0, because it assumes the transfer is finished. With `DDS = 1`, it keeps going (RM0390, 13.8.1).

> 💡 Without DMA, scan mode is almost useless: all channels share one `ADC_DR`, so the second result overwrites the first before the CPU can read it. DMA is what makes scanning several channels practical (RM0390, 13.8.1).

### When the DMA falls behind: overrun

If a new conversion finishes before the DMA has read the previous one, the ADC sets `OVR` in `ADC_SR`, **stops sending DMA requests**, and ignores further triggers. Clearing `OVR` alone doesn't help: RM0390 (13.8.1) says to set up the DMA stream again, clear `OVR`, and only then let the next trigger start a conversion. The example does exactly that in `adc_dma_restart()`.

---

## UART with DMA

### Sending

Sending is the simpler direction. Fill a buffer, tell the DMA how many bytes, and go on:

```c
DMA1_HIFCR  = S6_ALL;                        /* old flags must be cleared before EN */
DMA1_S6M0AR = (uint32_t)tx_buffer;
DMA1_S6NDTR = length;
DMA1_S6CR  |= 1U;                            /* EN: the DMA now feeds USART2 */
```

`DMAT = 1` in `USART2_CR3` makes the UART request a byte from the DMA each time its transmit register is empty (RM0390, 25.6.6). The transfer-complete interrupt sets `tx_busy = 0`. Until then, **don't touch `tx_buffer`**: the DMA is still reading it.

### Receiving: the length problem

Receiving is harder, because nobody tells you how many bytes will come. A DMA transfer of 64 bytes completes only after 64 bytes. If someone types `hello` and presses Enter, the transfer complete interrupt never comes.

The solution has two parts:

1. **A circular buffer.** DMA1 Stream 5 writes every received byte into `rx_buffer[64]` and wraps around forever. `DMAR = 1` in `USART2_CR3` makes the UART request the DMA for each received byte.
2. **The IDLE line interrupt.** The UART sets `IDLE` in `USART_SR` when the line has been quiet for one whole frame after a byte (RM0390, 25.6.1). That is the end of a burst. `IDLEIE = 1` in `USART_CR1` makes it an interrupt.

Where did the DMA stop? `NDTR` counts down from 64, so the position is:

```c
static uint32_t rx_position(void)
{
    return (RX_SIZE - DMA1_S5NDTR) % RX_SIZE;
}
```

The main loop remembers how far it has read (`rx_tail`) and processes everything from there up to the DMA's position, wrapping around at the end of the buffer. The IDLE, HT, and TC events all only update `rx_head` and set a flag:

```c
void USART2_IRQHandler(void)
{
    if ((USART2_SR & SR_IDLE) != 0U)
    {
        (void)USART2_DR;                     /* IDLE is cleared by reading SR, then DR */
        rx_head  = rx_position();
        rx_event = 1U;
    }
}
```

> 💡 Why HT and TC too? A burst longer than half the buffer doesn't pause until it is over. Without the HT and TC events, the DMA would wrap around and write over the beginning before the IDLE interrupt came.

Compared with [07-uart-echo](../examples/07-uart-echo/README.md), which interrupted the CPU for every byte, this example interrupts it about once per burst.

---

## Common Pitfalls with Buffers

**The buffer must outlive the transfer.** The DMA only knows an address. If that address is a local array, it is gone when the function returns, and the DMA keeps writing into whatever uses that stack space next:

```c
void start_reading(void)
{
    uint16_t samples[64];                    /* ❌ on the stack: gone after return */
    DMA2_S0M0AR = (uint32_t)samples;
}
```

Use a global or `static` buffer, like the examples.

**Declare it `volatile`.** The compiler doesn't know that the DMA changes the buffer. Without `volatile`, it may keep an old value in a register and never read the new one.

**Don't read the half the DMA is writing.** Use HT and TC to know which half is safe, and finish before the DMA comes back.

**Don't change a buffer the DMA is still sending.** Wait for the transfer complete interrupt, or use two buffers and switch between them.

**Match the sizes.** `PSIZE` and `MSIZE` must fit the data: 16 bits for the ADC (results up to 4095), 8 bits for the UART. With `MSIZE = 32` bits and a `uint16_t` array, every sample takes two elements.

> 💡 Faster Cortex-M7 chips, such as the STM32F7 and H7, have a data cache. There, the CPU can read old data from its cache while the DMA has already written new data to RAM, and you must clean or invalidate the cache. The STM32F446's Cortex-M4 has no data cache: its ART accelerator only caches flash (RM0390, 3.4.2), so this problem doesn't exist here.

---

## The Same with HAL

CubeMX sets up streams and channels in the DMA Settings tab of each peripheral. The HAL then offers functions like these:

| HAL function | What it does |
|--------------|--------------|
| `HAL_ADC_Start_DMA(&hadc1, buf, n)` | ADC results into `buf` |
| `HAL_UART_Transmit_DMA(&huart2, buf, n)` | Send `buf` |
| `HAL_UARTEx_ReceiveToIdle_DMA(&huart2, buf, n)` | Receive until the line goes idle |
| `HAL_ADC_ConvHalfCpltCallback()`, `HAL_ADC_ConvCpltCallback()` | Your code for HT and TC |

Underneath, they set the same registers as the examples.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| Nothing is transferred, no interrupt | Wrong stream or channel for the peripheral (check RM0390 Table 28/29), or the DMA clock (`DMA1EN`/`DMA2EN`) is off |
| The stream doesn't start again | Flags of the last transfer are still set: clear them in `DMA_xIFCR` before `EN` |
| The interrupt handler runs again and again | The flag isn't cleared in the handler |
| Only the first value changes, the rest of the array stays 0 | `MINC = 0` |
| Every second element is 0 | `MSIZE` is 32 bits but the array is `uint16_t` |
| ADC with DMA stops after a while | ADC overrun (`OVR`): the DMA was too slow or blocked. Set the DMA up again |
| The ADC stops after one buffer in circular mode | `DDS = 0` in `ADC_CR2` |
| Short UART messages are only processed when more text arrives | No IDLE line interrupt: the transfer is never complete |
| Received text is garbage after a long burst | The ring buffer wrapped around before the main loop read it |
| Random corruption somewhere else in RAM | The DMA buffer was a local variable that no longer exists |

---

## Try It Yourself

1. Run the [ADC example](../examples/11-dma-adc/README.md). Change `SCANS` to 256. How often does the DMA interrupt now? How much longer may the main loop take?
2. Add a third channel to the scan, for example A1 (PA1, channel 1). What changes in `SQR1`, `SQR3`, and the averaging loop?
3. Remove `DDS` from `ADC_CR2`. What happens after the first 128 samples?
4. In the [UART example](../examples/11-dma-uart/README.md), shrink `RX_SIZE` to 16 and paste a long sentence. What goes wrong, and which counter shows it?
5. Replace polling with the DMA in [07-spi-loopback](../examples/07-spi-loopback/README.md): SPI1_TX and SPI1_RX are on DMA2 (RM0390, Table 29).

---

[⬆️ Advanced Topics](README.md) | [Next: Low-Power Modes](low-power.md) ➡️
