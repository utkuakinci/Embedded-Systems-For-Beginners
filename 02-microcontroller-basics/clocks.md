# Clocks

> 🚧 **Status:** Draft — content coming soon.

The signal that sets the pace for the whole chip.

## Topics Covered

- Internal and external clock sources
- The PLL
- The clock tree and bus prescalers
- Enabling a peripheral's clock

## In Simple Terms

The clock is the **drummer on a rowing boat**: everyone moves on the beat. A faster beat gets more done but uses more energy. Different teams can row to every second or fourth beat (**prescalers**). A peripheral whose clock is switched off can't hear the drum, so it doesn't move at all.

**Example:** you configure a GPIO pin correctly and nothing happens, because you forgot to turn on that port's clock in the RCC.

---

⬅️ [Previous: Memory: Flash & RAM](memory.md) | [⬆️ Microcontroller Basics](README.md) | [Next: Registers](registers.md) ➡️
