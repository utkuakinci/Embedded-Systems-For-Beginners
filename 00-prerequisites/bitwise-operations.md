# Bitwise Operations

> 🚧 **Status:** Draft — content coming soon.

Set, clear, toggle, and test single bits without touching the others.

## Topics Covered

- AND, OR, XOR, NOT, and shifts
- Bit masks
- Set, clear, toggle, and test patterns
- Working with multi-bit fields

## In Simple Terms

A register is a **row of light switches**, and a **mask** is a piece of cardboard with holes cut in it: you can only reach the switches under the holes. **OR** turns the chosen switches on, **AND** with an inverted mask turns them off, and **XOR** flips them. All the other switches stay as they were.

**Example:** `value |= (1U << 5)` turns on switch number 5 and leaves the other 31 alone.

---

⬅️ [Previous: Number Systems](number-systems.md) | [⬆️ Prerequisites](README.md)
