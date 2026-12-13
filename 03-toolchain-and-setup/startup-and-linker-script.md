# Startup Code & Linker Script

> 🚧 **Status:** Draft — content coming soon.

What runs before `main()`, and who decides where everything goes.

## Topics Covered

- The vector table and the reset handler
- `.text`, `.data`, and `.bss`
- What a linker script describes
- Reading the map file

## In Simple Terms

The **linker script** is the kitchen's **floor plan**: it says how large each room is and what belongs where. The **startup code** is the **opening routine** before the first customer: set out the prepared ingredients (`.data`), wipe the empty plates (`.bss`), and then call the cook (`main`).

**Example:** `int speed = 10;` at the top of a file already holds 10 on the first line of `main()`, because the startup code copied that value from flash to RAM.

---

⬅️ [Previous: The Build Process](build-process.md) | [⬆️ Toolchain & Setup](README.md) | [Next: Flashing the Board](flashing.md) ➡️
