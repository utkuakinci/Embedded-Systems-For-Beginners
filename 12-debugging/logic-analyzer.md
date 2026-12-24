# Logic Analyzer

The debugger shows what happens inside the chip. It can't show what happens on the wires: whether the sensor answered, whether the clock really runs at 100 kHz, or how long an interrupt takes while everything runs at full speed. A **logic analyzer** records the digital signals on several wires and decodes them into bytes and protocol frames. This lesson compares it with an oscilloscope, connects it correctly, chooses a sample rate and a trigger, decodes UART, I2C, and SPI, and uses spare pins to measure the program's own timing.

## Topics Covered

- Logic analyzer and oscilloscope
- Connecting probes and ground
- Sample rate and triggers
- Decoding UART, I2C, and SPI

## In Simple Terms

A logic analyzer is a **security camera for wires**. The sender says "I sent it", and the receiver says "nothing arrived". The recording shows what really happened. An **oscilloscope** shows the exact shape of a signal; a logic analyzer shows only high and low, but usually on more wires at once.

**Example:** the sensor doesn't answer. The recording shows a NACK right after the address, so you check the address and the wiring instead of rewriting your code.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | |
| USB logic analyzer | An inexpensive 8-channel, 24 MS/s analyzer is enough for everything in this guide |
| Analyzer software | For example the free, open-source PulseView (sigrok), or the software that came with your analyzer |
| Jumper wires | Female-to-male, to reach the Nucleo's headers |

The examples in this lesson: [timing pins](../examples/12-timing-pins/README.md), plus the protocol examples from module 07: [UART echo](../examples/07-uart-echo/README.md), [I2C scan](../examples/07-i2c-scan/README.md), and [SPI loopback](../examples/07-spi-loopback/README.md).

---

## Logic Analyzer or Oscilloscope?

| | Logic analyzer | Oscilloscope |
|---|---|---|
| Shows | 0 or 1, on 8 to 16 channels | The real voltage, on 2 to 4 channels |
| Good for | Protocols, timing between several signals, long recordings | Signal quality: rise times, noise, ringing, analog levels |
| Decodes protocols | Yes, in the software | Some models |
| Price | Cheap models cost little | More, for the same speed |
| Can't see | A signal that is "almost" high: it shows 0 or 1 anyway | Many signals at once |

They complement each other. If the analyzer shows bits that make no sense, the oscilloscope shows **why**: a slow edge from a pull-up that is too weak, ringing on a long wire, or a level that never quite reaches 3.3 V.

```text
What the wire really does:        What the logic analyzer records:

3.3 V      ╭──────╮                          ┌──────┐
          ╱        ╲              threshold  │      │
         ╱          ╲  ← slow                │      │
0 V ────╯            ╲────          ─────────┘      └─────
```

---

## Connecting Probes and Ground

1. **Ground first.** Connect the analyzer's GND to a GND pin of the Nucleo. Every voltage is measured against ground. Without a common ground, the recording shows nonsense, and in a bad case current flows where it shouldn't.
2. **Then the signals.** One channel per wire. On the Nucleo, the Arduino and morpho headers give access to most pins (UM1724, Tables 19 and 29).
3. **Check the levels.** The STM32 works with 3.3 V logic. Make sure the analyzer's inputs accept it, and never connect a channel to a voltage higher than its rating.

Where to find the signals of the module 07 examples:

| Signal | Nucleo pin |
|--------|-----------|
| USART2 TX (PA2) | CN10 pin 35 (morpho). It is not on D1 by default: SB62 is open (UM1724, 7.10) |
| I2C1 SCL / SDA (PB8 / PB9) | D15 / D14 |
| SPI1 SCK / MISO / MOSI (PA5 / PA6 / PA7) | D13 / D12 / D11 |
| Timing pins (PA8 / PA9) | D7 / D8 |

> ⚠️ A probe adds a little capacitance to the wire. On slow signals like these it doesn't matter. On very fast signals, keep the wires short.

---

## Sample Rate and Triggers

The analyzer samples each channel at a fixed rate and stores 0 or 1. A pulse shorter than the time between two samples can disappear completely, and every edge is shifted by up to one sample period.

> 💡 Rule of thumb: sample **at least 4 times, better 10 times**, faster than the fastest signal you want to see.

| Signal | Fastest change | Sample rate |
|--------|---------------|-------------|
| UART at 115 200 baud | One bit = 8.7 µs | 1 MS/s is plenty |
| I2C at 100 kHz | SCL period 10 µs | 1 to 2 MS/s |
| SPI at 1 MHz | SCK period 1 µs | 4 to 10 MS/s |
| Interrupt timing at 16 MHz | Pulses of a few µs | 4 MS/s or more |

A higher rate fills the memory faster. If the recording must cover seconds, choose the lowest rate that still works.

A **trigger** starts the recording at the interesting moment instead of you pressing Start and hoping:

- **Edge trigger:** start on a falling edge of the UART line (the start bit of the first byte), or of SDA while SCL is high (an I2C START).
- **Pattern trigger:** start when several channels have given values, for example chip select low.
- **Pre-trigger:** keep some samples from before the trigger, to see what led up to it.

---

## Decoding UART, I2C, and SPI

Raw edges are hard to read. A **protocol decoder** in the software turns them into bytes. It needs to know the settings, exactly like the receiver does.

### UART

Settings: the channel, the baud rate (115 200), 8 data bits, no parity, 1 stop bit, idle high.

The line idles high. Each byte starts with a low **start bit**, then come 8 data bits, the lowest bit first, and a high **stop bit**. At 115 200 baud, each bit lasts 8.7 µs:

```text
 idle   start  b0  b1  b2  b3  b4  b5  b6  b7  stop   idle
 ──────┐     ┌───...                       ...┌──────────
       └─────┘   (data bits: high = 1, low = 0)
```

Record the [UART echo](../examples/07-uart-echo/README.md) on CN10 pin 35 while you press reset: the decoder shows `Hello from the Nucleo-F446RE!` byte by byte. If it shows garbage, the baud rate in the decoder or in the program is wrong, the same symptom a terminal shows.

### I2C

Settings: SCL and SDA channels. The decoder finds START and STOP by itself and shows the address, read or write, every data byte, and **ACK or NACK** after each byte.

Record the [I2C scan](../examples/07-i2c-scan/README.md). Each address that nobody owns ends in a NACK. The one where your sensor answers ends in an ACK. That is the most useful thing a logic analyzer shows in I2C: **did anyone answer at all?**

| What you see | What it means |
|--------------|---------------|
| No activity on SCL | The I2C peripheral isn't running: clock, pin mode, or alternate function |
| START, address, NACK | Nobody with that address: wrong address (7-bit vs 8-bit), wiring, or the device has no power |
| SCL or SDA stuck low | A device holds the bus, or a missing pull-up |
| Slow, rounded edges (on a scope) | Pull-ups too weak for the speed |

### SPI

Settings: SCK, MOSI, MISO, CS, and the mode: CPOL and CPHA must match what the program uses (mode 0 in the [SPI loopback](../examples/07-spi-loopback/README.md)). Wrong mode settings in the decoder show bytes that are shifted by one bit, a sign worth knowing when the real devices disagree too.

---

## Measuring Your Own Timing

A logic analyzer can also measure the program itself. Set a spare pin high at the start of the code you want to measure and low at the end. One store to `GPIOx_BSRR` takes only a few cycles, so the measurement hardly changes what it measures, unlike a breakpoint or a UART print.

The [timing pins example](../examples/12-timing-pins/README.md) does this for a timer interrupt:

```c
void TIM2_IRQHandler(void)
{
    PIN_HIGH(ISR_PIN);                       /* D7 high: the handler starts */
    ...
    PIN_LOW(ISR_PIN);                        /* D7 low: the handler ends */
}
```

and toggles D8 in the main loop. The recording shows:

```text
D7 (interrupt) ─┐█┌────────────────┐█┌────────────────┐█┌───
                └─┘                └─┘                └─┘
D8 (main loop) ▌▌▌ ▌▌▌▌▌▌▌▌▌▌▌▌▌▌▌▌ ▌▌▌▌▌▌▌▌▌▌▌▌▌▌▌▌▌▌ ▌▌▌▌▌
                  ↑ gap: main loop interrupted
               |←────── 1 ms ─────→|
```

- The **width** of each D7 pulse is the handler's duration.
- The **period** confirms the timer's 1 ms.
- The **gaps** on D8 show the CPU time the main loop loses.

Hold B1, and the handler does ten times as much work: the pulses grow, and so do the gaps. The same method measures interrupt latency (from an input edge to the start of the handler), the time a function takes, or jitter between runs.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| Random edges, nonsense data | No common ground |
| Short pulses missing, or edges jumping around | Sample rate too low |
| The decoder shows garbage for UART | Wrong baud rate, data bits, parity, or polarity in the decoder |
| SPI bytes look shifted by one bit | Wrong CPOL/CPHA in the decoder |
| The recording misses the event | No trigger, or the trigger fired on an earlier, unrelated edge |
| The signal looks fine on the analyzer but the receiver fails | A signal-quality problem the analyzer can't see: check with an oscilloscope |
| The measured time includes extra microseconds | The pin was set after some code had already run, or cleared too late |

---

## Try It Yourself

1. Record the [timing pins example](../examples/12-timing-pins/README.md). Measure the handler's duration, with and without B1 held.
2. Record the [I2C scan](../examples/07-i2c-scan/README.md) with a sensor connected. Find the address that answers with ACK, and the bytes that follow it.
3. Record the UART greeting of the [UART echo](../examples/07-uart-echo/README.md). Set the decoder to 9600 baud. What does it show?
4. In the [DMA UART example](../examples/11-dma-uart/README.md), add a timing pin in the IDLE line interrupt. How long after the last received byte does it fire?
5. Measure interrupt latency: in the [button interrupt example](../examples/04-button-interrupt/README.md), set a pin high first thing in the handler and record it together with the button pin, PC13 on CN7 pin 23 (UM1724, Table 29). How long is the delay?

---

⬅️ [Previous: HardFaults](hardfault.md) | [⬆️ Debugging & Troubleshooting](README.md) | [Next: Common Errors](common-errors.md) ➡️
