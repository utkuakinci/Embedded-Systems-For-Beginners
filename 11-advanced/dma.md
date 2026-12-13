# DMA

> 🚧 **Status:** Draft — content coming soon.

Move data while the CPU does something else.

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

[⬆️ Advanced Topics](README.md) | [Next: Low-Power Modes](low-power.md) ➡️
