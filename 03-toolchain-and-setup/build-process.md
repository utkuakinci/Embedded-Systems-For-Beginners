# The Build Process

> 🚧 **Status:** Draft — content coming soon.

What happens between your C files and the firmware file.

## Topics Covered

- Preprocessing, compiling, assembling, and linking
- Object files
- ELF, BIN, and HEX files
- Compiler flags and optimization levels
- Reading the first error message

## In Simple Terms

Building firmware is like **publishing a cookbook**. The **compiler** translates each chapter (each `.c` file) separately into the cook's language. The **linker** then binds the chapters into one book and fills in every "see page ..." reference.

**Example:** `undefined reference to 'led_on'` means one chapter says "see the recipe led_on", but no chapter contains it.

---

⬅️ [Previous: Installing the Tools](installation.md) | [⬆️ Toolchain & Setup](README.md) | [Next: Startup Code & Linker Script](startup-and-linker-script.md) ➡️
