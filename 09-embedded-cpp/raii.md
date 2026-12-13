# RAII

> 🚧 **Status:** Draft — content coming soon.

Let the compiler do the cleaning up.

## Topics Covered

- Constructors and destructors as a pair
- Scope-based cleanup
- An RAII guard for a chip-select pin
- An RAII guard for a critical section

## In Simple Terms

RAII is a **hotel room key card**. Put the card in the slot and the lights come on; take it with you when you leave and they go off. You can't forget the lights, because leaving the room does it for you, whichever door you use.

**Example:** a guard object pulls chip select low when it is created. When the function ends, even through an early `return`, the line goes high again.

---

⬅️ [Previous: Classes for Hardware](classes.md) | [⬆️ Embedded C++](README.md) | [Next: Templates](templates.md) ➡️
