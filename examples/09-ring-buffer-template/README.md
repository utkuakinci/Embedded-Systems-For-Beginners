# C++: A Ring Buffer Template

One `RingBuffer` class template, used twice: for received UART characters (`RingBuffer<uint8_t, 64>`) and for potentiometer readings (`RingBuffer<uint16_t, 16>`). The compiler builds a separate, fixed-size version for each. A `constexpr` function calculates the UART's baud rate register at compile time.

It belongs to the lesson [Templates](../../09-embedded-cpp/templates.md).

## Wiring

No wires are needed for the UART: it runs through the ST-LINK, as in the [UART echo example](../07-uart-echo/README.md).

Optional: a potentiometer with its middle pin on **A0** (outer pins to 3V3 and GND), for the `a` command. Without it, A0 floats and the average wanders.

## Files

| File | Contents |
|------|----------|
| [ring_buffer.hpp](ring_buffer.hpp) | The `RingBuffer<T, N>` class template |
| [main.cpp](main.cpp) | `constexpr` baud rate calculation, the USART2 interrupt, the main loop |

## Try It

Open a serial terminal at **115200 baud** and press reset (B2):

```text
RingBuffer<uint8_t, 64> and RingBuffer<uint16_t, 16>
a = average of A0, s = buffer status
> a
average of A0: 2047
> s
characters waiting: 0 of 63, A0 readings: 15 of 15
```

Every character you type comes back. Paste a long text into the terminal at once: `largestBacklog` in the debugger shows how many characters waited in the buffer, and `droppedCharacters` stays 0 as long as the buffer is big enough.

Change `16` to `12` in `RingBuffer<uint16_t, 16>` and build again. The compiler stops with "RingBuffer size must be a power of two": the mistake is caught before the program ever runs.

## Build and Flash

```bash
make          # build build/ring_buffer_template.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
