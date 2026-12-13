# SPI

> 🚧 **Status:** Draft — content coming soon.

Exchange data quickly over short distances.

## Topics Covered

- SCK, MOSI, MISO, and CS
- Clock polarity and phase (modes 0 to 3)
- Full-duplex transfers
- SPI and I2C compared

## In Simple Terms

SPI is like **swapping cards across a table to a steady beat**. On every beat of the **clock**, each side hands over one card and receives one. With several partners at the table, you tap one on the shoulder (**chip select**) to show whose turn it is. It is usually faster than I2C, but each partner normally needs its own chip-select wire.

**Example:** to read one byte from a sensor, you also have to send one, often a meaningless dummy byte, because cards are always swapped.

---

⬅️ [Previous: I2C](i2c.md) | [⬆️ Communication Protocols](README.md) | [Next: CAN Bus](can.md) ➡️
