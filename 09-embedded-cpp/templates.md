# Templates

> 🚧 **Status:** Draft — content coming soon.

Write code once for many types and sizes, and decide at compile time.

## Topics Covered

- Function and class templates
- Non-type parameters such as buffer sizes
- `constexpr`
- A fixed-size ring buffer

## In Simple Terms

A template is a **form with blanks**. You write "a box for ___ items of type ___" once, and the compiler fills in the blanks and builds a separate, made-to-measure box for each version you ask for. The work is done in the factory, not while the program runs.

**Example:** `RingBuffer<uint8_t, 64>` holds 64 bytes of UART data, and `RingBuffer<uint16_t, 16>` holds 16 ADC samples. Both come from the same code.

---

⬅️ [Previous: RAII](raii.md) | [⬆️ Embedded C++](README.md) | [Next: What C++ Costs](cost-of-cpp.md) ➡️
