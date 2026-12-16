# Memory: Flash & RAM

On your computer, memory seems endless. On a microcontroller, you can count it: the STM32F446RE has 512 KB of flash and 128 KB of RAM. This lesson explains where each part of your program ends up, what survives a reset or a power cut, and what happens when the memory runs out.

## Topics Covered

- Flash and SRAM
- Where your code and variables are stored
- Stack, heap, and global variables
- What happens at reset and power-off
- Running out of memory

## In Simple Terms

**Flash** is the printed **cookbook**: it keeps its contents when the lights go out. **RAM** is the **countertop**: quick to reach, but small, and cleared when the power goes off. The **stack** is a pile of plates on that counter: if it grows too high, it topples onto everything else.

**Example:** a button counter kept in a normal variable starts from 0 again after every restart, because the countertop is cleaned before the cook begins.

---

## Two Kinds of Memory

| | Flash | SRAM |
|---|-------|------|
| Size on the STM32F446RE | 512 KB | 128 KB |
| Start address | `0x0800 0000` | `0x2000 0000` |
| Contents after power-off | Kept | Lost |
| Reading | Fast | Fast |
| Writing | Slow, in large blocks, and only from special code | Fast, byte by byte |
| Typical contents | Program code, constants | Variables, stack, heap |
| Wear | Limited number of erase cycles | None |

**Flash** stores your program. It keeps its contents for years without power. Your program can't simply overwrite a single variable in it, though: flash must first be **erased** in large blocks called sectors (16 KB to 128 KB on this chip), and every erase wears it out a little.

**SRAM** (static RAM) holds everything that changes while the program runs. It is the only memory where ordinary variables can live.

> 💡 128 KB is enough for a lot of firmware. But a single array such as `uint32_t samples[40000];` uses 160 KB and doesn't fit.

---

## Where Does Each Part of a Program Go?

The compiler and linker sort your program into **sections**. Each section has a name, and each goes into flash or RAM:

```c
#include <stdint.h>

const uint16_t table[4] = {10, 20, 30, 40};   /* .rodata -> flash */
uint32_t counter = 5;                         /* .data   -> RAM, start value from flash */
uint32_t total;                               /* .bss    -> RAM, set to 0 */

void count(void)                              /* .text   -> flash */
{
    uint32_t local = counter * 2;             /* stack   -> RAM */
    total += local;
}
```

| Section | Contains | Lives in |
|---------|----------|----------|
| `.text` | Program code | Flash |
| `.rodata` | Constants (`const`) and string literals | Flash |
| `.data` | Global and `static` variables with a start value | RAM, with a copy of the start value in flash |
| `.bss` | Global and `static` variables without a start value | RAM, filled with zeros |
| Stack | Local variables, function parameters, return addresses | RAM |
| Heap | Memory requested with `malloc` | RAM |

`.data` is the interesting one. A variable like `counter = 5` must be in RAM, because the program may change it. But RAM forgets everything at power-off, so where does the 5 come from? The start value is stored in flash, and a small piece of code copies it to RAM before `main()` starts. You will read that code in [Startup Code & Linker Script](../03-toolchain-and-setup/startup-and-linker-script.md).

### The layout of RAM

```text
0x2000 0000  +-------------------+  low addresses
             | .data             |
             | .bss              |
             +-------------------+
             | heap              |  grows upwards (if used)
             |        |          |
             |        v          |
             |                   |
             |        ^          |
             |        |          |
             | stack             |  grows downwards
0x2001 FFFF  +-------------------+  high addresses: end of RAM
```

The stack starts at the **top** of RAM and grows **downwards**, towards the other data.

---

## The Stack

Every time a function is called, it gets a new area on the stack for its local variables and the address to return to. When the function returns, that area is free again. This is fast and automatic, which is why local variables are the normal choice.

The stack gets **deep** when:

- functions call other functions, which call more functions
- a function has large local arrays, such as `uint8_t buffer[4096];`
- a function calls itself (**recursion**)

### When the plates fall over

If the stack grows into `.bss` or `.data`, it silently overwrites your global variables. A **stack overflow** on a microcontroller usually doesn't produce an error message. Instead, you see strange effects: a variable changes by itself, or the program crashes in a place that has nothing to do with the cause.

Ways to stay safe:

- Keep large buffers out of functions: make them `static` or global, so the linker counts them.
- Avoid recursion.
- In the [RTOS module](../10-rtos/tasks.md), you will learn to measure how much stack each task really uses.

---

## The Heap

`malloc` takes memory from the heap while the program runs. Many embedded projects avoid it, or allow it only during start-up:

- **It can fail** at any time, and your firmware has no user to show an error to.
- **The heap can fragment.** After many `malloc` and `free` calls, there may be enough free memory in total, but no single piece large enough.
- **It is hard to predict.** You can't tell in advance whether the program will still work after a week.

Prefer arrays with a fixed size. The linker then tells you **at build time** whether everything fits.

---

## Reset and Power-Off

| Event | Flash | RAM |
|-------|-------|-----|
| Power-off | Kept | Lost |
| Reset (B2 button, watchdog, new firmware) | Kept | Kept by the hardware, but `.data` and `.bss` are set again by the startup code |

So after a reset, `counter` is 5 again and `total` is 0, even though RAM itself didn't lose power. The startup code "cleans the countertop" before every start.

### Keeping data through a power cut

| Option | Note |
|--------|------|
| Write it to a flash sector | Erases a whole sector, and flash wears out after many erases (DS10693 lists 10 000 cycles). Write rarely |
| Backup SRAM (4 KB) | Kept as long as the chip's VBAT pin has power, e.g. from a coin cell |
| External EEPROM or FRAM | A separate chip, often connected over I2C |

For settings that change rarely, such as a calibration value, flash is fine. For a counter that changes every second, it isn't.

---

## How Full Is My Memory?

After every build, the IDE shows how much flash and RAM your program uses:

```text
   text    data     bss     dec     hex filename
   6184      20    1572    7776    1e60 blinky.elf
```

These numbers are only an example. Read them like this:

| Column | Counts | Uses |
|--------|--------|------|
| `text` | Code and constants | Flash |
| `data` | Variables with start values | Flash **and** RAM |
| `bss` | Variables set to zero | RAM |

```text
Flash used = text + data          = 6184 + 20   = 6204 bytes
RAM used   = data + bss (+ stack) = 20 + 1572   = 1592 bytes, plus the stack
```

The stack isn't included, because its size is only known while the program runs. The linker script reserves a minimum size for it.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| `region RAM overflowed` or `region FLASH overflowed` at build time | Too much data or code. Look for large arrays, or turn on optimization |
| A global variable changes by itself | A stack overflow or an array written past its end |
| A large local array crashes the program | It doesn't fit on the stack. Make it `static` |
| A constant table uses RAM | `const` is missing, so the table is placed in `.data` |
| A setting is lost after power-off | It is only stored in RAM |
| The program works for days and then crashes | Heap fragmentation, or a slowly growing stack |

---

## Try It Yourself

1. For each line of the example program above, say whether it uses flash, RAM, or both.
2. How many `uint16_t` values fit into the STM32F446RE's RAM if nothing else used it?
3. A build prints `text = 20000`, `data = 300`, `bss = 4000`. Calculate the flash and RAM use. What percentage of each is used?
4. A function contains `char message[2048];` and calls itself 30 times. How much stack does it need, at least?
5. Your device should count how often it was switched on. Where would you store the counter, and how often would it be written?

---

⬅️ [Previous: Inside the STM32F446RE](architecture.md) | [⬆️ Microcontroller Basics](README.md) | [Next: Clocks](clocks.md) ➡️
