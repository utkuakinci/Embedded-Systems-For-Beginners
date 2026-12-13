# Classes for Hardware

> 🚧 **Status:** Draft — content coming soon.

Group a piece of hardware with the functions that control it.

## Topics Covered

- From C structs and functions to classes
- Constructors
- Encapsulation with `private`
- Mixing C and C++ (`extern "C"`)

## In Simple Terms

A **class** is a cookie cutter, and an **object** is a cookie made with it. Design the shape "LED" once, then make as many LEDs as you need, each with its own pin. **`private`** is the sealed case of a device: you use the buttons outside and don't touch the wires inside.

**Example:** `green` and `red` are two `Led` objects from the same cutter. Calling `green.on()` doesn't affect the red one.

---

[⬆️ Embedded C++](README.md) | [Next: RAII](raii.md) ➡️
