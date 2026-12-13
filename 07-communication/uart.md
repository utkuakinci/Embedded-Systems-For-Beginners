# UART

> 🚧 **Status:** Draft — content coming soon.

Send text and data between two devices, starting with your computer.

## Topics Covered

- TX, RX, and common ground
- Baud rate and frame format
- Printing to a serial terminal through the ST-LINK
- Receiving with interrupts

## In Simple Terms

UART is **two people talking on the phone**. Each one's mouth goes to the other's ear, so **TX connects to RX**. There is no shared clock, so both must agree on the speaking speed (**baud rate**) beforehand. If one speaks at double speed, the other hears gibberish.

**Example:** the board sends `Hello` at 115200 baud. Set the terminal to 9600 and you see strange characters instead.

---

[⬆️ Communication Protocols](README.md) | [Next: I2C](i2c.md) ➡️
