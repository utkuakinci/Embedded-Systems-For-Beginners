# Registers

> 🚧 **Status:** Draft — content coming soon.

The memory addresses that switch the hardware on and off.

## Topics Covered

- Memory-mapped I/O
- Reading a register description in the reference manual
- Writing a register through a pointer
- CMSIS names and the HAL

## In Simple Terms

Registers are the **switches and indicator lights on a kitchen machine**. Flipping a switch (writing a bit) changes what the machine does, and looking at a light (reading a bit) tells you its state. The **HAL** is an assistant who flips the switches for you when you say "start the oven".

**Example:** writing 1 to bit 5 of `GPIOA->ODR` drives pin PA5 high, and the board's green LED turns on.

---

⬅️ [Previous: Clocks](clocks.md) | [⬆️ Microcontroller Basics](README.md)
