# CAN Bus

> 🚧 **Status:** Draft — content coming soon.

The robust network used in cars and machines.

## Topics Covered

- Differential signaling and termination
- The CAN transceiver
- Message IDs and arbitration
- Filters
- Loopback mode for testing without a second node

## In Simple Terms

CAN is a **meeting where everyone hears everything**. Speakers don't address a person; they announce a subject ("engine temperature: 90"), and whoever cares takes notes. If two start at the same moment, the **more important subject** (the lower ID) continues, and the other politely waits and tries again.

**Example:** messages with ID `0x100` and `0x200` start together. `0x100` goes through undisturbed, and `0x200` tries again afterwards.

---

⬅️ [Previous: SPI](spi.md) | [⬆️ Communication Protocols](README.md)
