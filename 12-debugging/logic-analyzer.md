# Logic Analyzer

> 🚧 **Status:** Draft — content coming soon.

See the signals on the wires.

## Topics Covered

- Logic analyzer and oscilloscope
- Connecting probes and ground
- Sample rate and triggers
- Decoding UART, I2C, and SPI

## In Simple Terms

A logic analyzer is a **security camera for wires**. The sender says "I sent it", and the receiver says "nothing arrived". The recording shows what really happened. An **oscilloscope** shows the exact shape of a signal; a logic analyzer shows only high and low, but usually on more wires at once.

**Example:** the sensor doesn't answer. The recording shows a NACK right after the address, so you check the address and the wiring instead of rewriting your code.

---

⬅️ [Previous: HardFaults](hardfault.md) | [⬆️ Debugging & Troubleshooting](README.md) | [Next: Common Errors](common-errors.md) ➡️
