# Templates

Firmware is full of code that is the same except for a type or a size: a ring buffer for bytes, another for ADC readings; a `max` for `int32_t`, another for `uint16_t`. In C, you copy the code, use macros, or pass `void *`. A C++ **template** lets you write it once, and the compiler builds a made-to-measure version for each type and size you use, checked at compile time. This lesson builds a ring buffer template and calculates a register value at compile time with `constexpr`.

## Topics Covered

- Function and class templates
- Non-type parameters such as buffer sizes
- `constexpr`
- A fixed-size ring buffer

## In Simple Terms

A template is a **form with blanks**. You write "a box for ___ items of type ___" once, and the compiler fills in the blanks and builds a separate, made-to-measure box for each version you ask for. The work is done in the factory, not while the program runs.

**Example:** `RingBuffer<uint8_t, 64>` holds 64 bytes of UART data, and `RingBuffer<uint16_t, 16>` holds 16 ADC samples. Both come from the same code.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | UART through the ST-LINK |
| Potentiometer (optional) | Middle pin on A0, outer pins on 3V3 and GND |

## Wiring

None for the UART. The optional potentiometer goes to **A0**, as in the [ADC lesson](../06-analog/adc.md#wiring).

---

## Function Templates

The same "larger of two values" for different types, in C:

```c
static inline int32_t  max_i32(int32_t a, int32_t b)   { return (a < b) ? b : a; }
static inline uint16_t max_u16(uint16_t a, uint16_t b) { return (a < b) ? b : a; }
/* ... one per type */

#define MAX(a, b) (((a) < (b)) ? (b) : (a))   /* or a macro: evaluates a or b twice */
```

As a template:

```cpp
template <typename T>
constexpr T largerOf(T a, T b)
{
    return (a < b) ? b : a;
}

uint32_t x = largerOf<uint32_t>(backlog, 10U);   // T = uint32_t, written out
int16_t  y = largerOf(a16, b16);                 // T = int16_t, worked out by the compiler
```

`T` is a placeholder for a type. When you call `largerOf` with `int16_t` values, the compiler **instantiates** the template: it generates a real function with `T` replaced by `int16_t`. A type that is never used generates no code.

Unlike the macro, each argument is evaluated exactly once, and both must have the same type: `largerOf(int16_t, uint32_t)` doesn't compile until you say which `T` you mean.

---

## Class Templates and Non-Type Parameters

A template parameter can also be a **value**, such as a size. The ring buffer from the [UART lesson](../07-communication/uart.md#receiving-with-an-interrupt) becomes:

```cpp
template <typename T, size_t N>
class RingBuffer
{
public:
    bool push(const T& value);
    bool pop(T& value);
    bool isEmpty() const;
    size_t size() const;

private:
    T               buffer_[N];          // the array is part of the object
    volatile size_t head_ = 0U;
    volatile size_t tail_ = 0U;
};

static RingBuffer<uint8_t, 64>  received;    // characters from the UART
static RingBuffer<uint16_t, 16> readings;    // ADC readings
```

Because `N` is known at compile time, the array lives **inside** the object: no heap, no pointer, no size stored at run time. The size of each object is fixed and visible in the map file. In the [ring buffer example](../examples/09-ring-buffer-template/README.md):

| Object | Array | Indices | Total |
|--------|-------|---------|-------|
| `RingBuffer<uint8_t, 64>` | 64 × 1 byte | 2 × 4 bytes | 72 bytes |
| `RingBuffer<uint16_t, 16>` | 16 × 2 bytes | 2 × 4 bytes | 40 bytes |

Together with two 4-byte counters, that is exactly the 120 bytes of `.bss` that GitHub Actions reports for the example.

### Checking at compile time: `static_assert`

The buffer uses `& (N - 1)` instead of `% N` to wrap around: one AND instruction instead of a division. That only works if `N` is a power of two. A `static_assert` makes the compiler check it:

```cpp
static_assert((N & (N - 1U)) == 0U, "RingBuffer size must be a power of two");
```

`RingBuffer<uint16_t, 12>` now stops the build with that message. The mistake can't reach the board.

### Pushing from an interrupt, popping in the main loop

The UART interrupt pushes, the main loop pops. Each index is written by only one side, as in the UART lesson. One more detail matters in a template that stores any type:

```cpp
bool push(const T& value)
{
    const size_t head = head_;
    const size_t next = (head + 1U) & mask;
    if (next == tail_)
    {
        return false;                            // full
    }
    buffer_[head] = value;
    __asm volatile ("" ::: "memory");            // compiler barrier
    head_ = next;
    return true;
}
```

`buffer_` isn't `volatile`, `head_` is. Without the barrier, the compiler may legally write `head_` **before** `buffer_[head]`: the main loop could then read a slot that hasn't been filled yet. The empty `asm` with `"memory"` emits no instruction, but forbids the compiler to move memory accesses across it.

### One copy per version

Every combination of template arguments is a separate class with its own code. `RingBuffer<uint8_t, 64>` and `RingBuffer<uint16_t, 16>` each get their own `push` and `pop`. This is the price of templates: more versions mean more flash. Small functions like these are often inlined anyway. For large templates, keep the parts that don't depend on `T` or `N` in a normal, non-template function.

---

## `constexpr`: Calculating at Compile Time

A `constexpr` function **can** run at compile time, when all its arguments are constants:

```cpp
constexpr uint32_t APB1_CLOCK = 16000000U;

// BRR for 16x oversampling: USARTDIV x 16 = clock / baud, rounded (RM0390, section 25.4.4)
constexpr uint32_t usartBrr(uint32_t clock, uint32_t baud)
{
    return (clock + (baud / 2U)) / baud;
}

USART2_BRR = usartBrr(APB1_CLOCK, 115200U);    // compiled as: USART2_BRR = 0x8B
```

`BRR` holds the divider in sixteenths: 12 bits of whole part and 4 bits of fraction ([UART](../07-communication/uart.md#calculating-brr)). Clock / baud is already the divider times 16, so rounding it gives the register value directly, carry into the whole part included.

The division happens in the compiler, not on the microcontroller. And `static_assert` can check the result against the reference manual while building:

```cpp
static_assert(usartBrr(APB1_CLOCK, 115200U) == 0x8BU, "matches RM0390, Table 152");
static_assert(usartBrr(APB1_CLOCK, 9600U) == 0x683U, "104.1875 x 16 = 1667");
```

Change the clock or the baud rate, and the value updates itself. Get the formula wrong, and the build fails.

| | `#define BRR 0x8B` | `const uint32_t` | `constexpr` function |
|---|---|---|---|
| Type checked | No | Yes | Yes |
| Calculated from other values | By hand | At run time, or by the optimizer | At compile time, guaranteed when used in a constant expression |
| Usable in `static_assert` and as a template argument | Yes | Only if initialized with a constant | Yes |

---

## Templates or Macros?

| | Macro | Template |
|---|---|---|
| Types checked | No: plain text replacement | Yes |
| Arguments evaluated | Possibly several times | Once |
| Error messages | Point into the expanded text | Point into the template, often long |
| Debugger | Can't step into a macro | Can step into the function |
| Usable from C | Yes | No |

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| `undefined reference` to a template function | The template's code is in a `.cpp` file. Templates must be fully visible where they are used: put them in the header |
| Very long error messages | A type doesn't support what the template does with it, for example `<`. Read the first lines: they name the line that failed |
| Flash grows a lot after adding a template | Many different template arguments: each makes a copy |
| `static_assert` fails | Working as intended: read its message |
| The main loop reads an old or empty slot from the ring buffer | Missing compiler barrier, or both sides write the same index |

---

## Try It Yourself

1. Run the [ring buffer example](../examples/09-ring-buffer-template/README.md). Paste a long text into the terminal and watch `largestBacklog`. Make the character buffer smaller (`16`) and paste again: what happens to `droppedCharacters`?
2. Try `RingBuffer<uint16_t, 12>` and read the compiler's message.
3. Add `bool peek(T& value) const`, which returns the oldest value without removing it. Use it to simplify `averageOfReadings()`.
4. Write `template <typename T, size_t N> T averageOf(const T (&values)[N])`, which averages any array. What does `N` become when you call it with `uint16_t samples[8]`?
5. Add `static_assert(usartBrr(APB1_CLOCK, 230400U) == ...)` with the value from RM0390, Table 152. Does the rounding formula agree with ST's table?

---

⬅️ [Previous: RAII](raii.md) | [⬆️ Embedded C++](README.md) | [Next: What C++ Costs](cost-of-cpp.md) ➡️
