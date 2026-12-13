# I2C

> 🚧 **Status:** Draft — content coming soon.

Connect many devices with only two signal wires.

## Topics Covered

- SDA, SCL, and pull-up resistors
- Addresses
- Start, stop, ACK, and NACK
- Scanning the bus
- Reading a sensor register

## In Simple Terms

I2C is a **classroom where the teacher calls students by number**. Everyone shares the same room (the two wires) and hears everything, but only the student whose number (**address**) is called answers: "here!" (**ACK**). Students don't speak unless asked, and two students with the same number cause confusion.

**Example:** a bus scan calls every number in turn. The temperature sensor answers "here!" at its own address, so you know the wiring works.

---

⬅️ [Previous: UART](uart.md) | [⬆️ Communication Protocols](README.md) | [Next: SPI](spi.md) ➡️
