# Startup Code & Linker Script

On a computer, the operating system loads your program and prepares memory before `main()` runs. On a microcontroller there is no operating system: two files in your project do that job. The **linker script** decides at build time where everything goes in flash and RAM. The **startup code** runs right after reset and prepares RAM for `main()`. You rarely change either, but understanding them explains global variables, the stack, and many crashes.

## Topics Covered

- What the CPU does after reset
- The vector table and the reset handler
- `.text`, `.data`, and `.bss`
- What a linker script describes
- Reading the map file

## In Simple Terms

The **linker script** is the kitchen's **floor plan**: it says how large each room is and what belongs where. The **startup code** is the **opening routine** before the first customer: set out the prepared ingredients (`.data`), wipe the empty plates (`.bss`), and then call the cook (`main`).

**Example:** `int speed = 10;` at the top of a file already holds 10 on the first line of `main()`, because the startup code copied that value from flash to RAM.

---

## What Happens After Reset

When you power the board or press the black reset button **B2**:

1. The chip reads the **BOOT0** pin to choose what appears at address `0x0000 0000`. With BOOT0 low (the default on the Nucleo board), that is the main flash, so address `0x0000 0000` shows the same bytes as `0x0800 0000`.
2. The CPU reads the 32-bit word at address `0x0000 0000` and loads it into the **stack pointer** (SP).
3. The CPU reads the word at `0x0000 0004` and **jumps** to that address. This is the **reset handler**.

| BOOT0 | Starts from | Used for |
|-------|-------------|----------|
| 0 | Main flash (`0x0800 0000`) | Your program. The normal case |
| 1 | System memory (`0x1FFF 0000`) | ST's built-in bootloader, which can flash the chip over UART or USB |

(RM0390, section 2.3, Table 2. With BOOT0 at 1, a second pin, BOOT1, selects between system memory and SRAM.)

That is all the hardware does. Everything else, including calling `main()`, is software: the startup code.

---

## The Vector Table

The first bytes of your firmware are the **vector table**: a list of addresses that the CPU reads when something happens.

| Offset | Entry | Read by the CPU when ... |
|--------|-------|--------------------------|
| `0x00` | Initial stack pointer | Reset (it is a value, not a function) |
| `0x04` | `Reset_Handler` | Reset |
| `0x08` | `NMI_Handler` | Non-maskable interrupt, for example a clock failure |
| `0x0C` | `HardFault_Handler` | A serious error, such as an invalid memory access ([HardFault](../12-debugging/hardfault.md)) |
| `0x10` - `0x3C` | Other Cortex-M exceptions | `SysTick_Handler` is at `0x3C` |
| `0x40` onwards | 97 interrupt handlers of the STM32F446 | Peripheral interrupts, such as `USART2_IRQHandler` |

The first 16 entries are the same on every Cortex-M4. The interrupt entries are specific to the chip (RM0390, Table 38). You will use them in [Interrupts](../04-gpio-and-interrupts/interrupts.md).

Here are the first eight bytes of the [bare-metal blink example](../examples/03-blink-bare-metal/README.md) after building:

```text
08000000: 00 00 02 20   9d 00 00 08
```

The Cortex-M4 stores numbers **little-endian**: the lowest byte first. Read backwards, they are:

| Bytes | Value | Meaning |
|-------|-------|---------|
| `00 00 02 20` | `0x2002 0000` | Initial SP: the end of the 128 KB of SRAM. The stack grows downwards from here |
| `9d 00 00 08` | `0x0800 009D` | Address of `Reset_Handler` |

`Reset_Handler` actually starts at `0x0800 009C`. The lowest bit is set to 1 to tell the CPU that the code uses **Thumb** instructions, the only kind the Cortex-M runs. The compiler and linker add this bit for you. If a handler address ever ends in an even digit, the CPU raises a HardFault.

> 💡 You can check this on your own board: in CubeProgrammer, read the first two words at `0x0800 0000` of any program.

---

## The Reset Handler

The reset handler prepares RAM, because RAM content is random after power-on ([Memory: Flash & RAM](../02-microcontroller-basics/memory.md)). A C program expects two things:

| Section | Holds | Must contain at `main()` | How |
|---------|-------|--------------------------|-----|
| `.data` | Global and `static` variables with a value: `int speed = 10;` | Their initial values | **Copy** the values from flash to RAM |
| `.bss` | Global and `static` variables without a value, or `= 0`: `int count;` | Zeros | **Fill** the area with zeros |

Here is the reset handler of the bare-metal example ([startup.c](../examples/03-blink-bare-metal/startup.c)):

```c
void Reset_Handler(void)
{
    uint32_t *src = &_sidata;
    uint32_t *dst = &_sdata;

    /* 1. Copy the initial values of .data from flash to RAM */
    while (dst < &_edata)
    {
        *dst++ = *src++;
    }

    /* 2. Fill .bss with zeros */
    for (dst = &_sbss; dst < &_ebss; dst++)
    {
        *dst = 0U;
    }

    /* 3. Start the program */
    main();

    /* main() should never return. If it does, stop here. */
    while (1)
    {
    }
}
```

The names that start with `_s` and `_e` (start and end) don't come from C code. The **linker script** defines them, and the startup code only uses their addresses.

### The startup code in a CubeMX project

A project generated by CubeMX contains `startup_stm32f446xx.s`, written in assembly. It does the same, plus two extra steps:

1. Set the stack pointer to `_estack`.
2. Call `SystemInit()` (in `system_stm32f4xx.c`). Among other things, it switches on the FPU, so that `float` instructions don't cause a fault.
3. Copy `.data` and clear `.bss`, like above.
4. Call `__libc_init_array()`, which runs the constructors of C++ objects and the initialization of the C library.
5. Call `main()`.

It also lists all 113 vector table entries. Every interrupt handler is defined as a **weak** alias of `Default_Handler`, an endless loop. When you write a function with exactly the same name, such as `void USART2_IRQHandler(void)`, yours replaces the weak one. If you misspell the name, nothing warns you: the interrupt goes to the endless loop.

---

## The Linker Script

The linker script tells the linker two things: **what memory exists**, and **which section goes where**. Here is the one from the bare-metal example ([linker.ld](../examples/03-blink-bare-metal/linker.ld)), shortened:

```text
ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 512K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
}

_estack = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
    .isr_vector : { KEEP(*(.isr_vector)) } > FLASH

    .text :       { *(.text*) *(.rodata*) } > FLASH

    _sidata = LOADADDR(.data);
    .data :       { _sdata = .; *(.data*) _edata = .; } > RAM AT > FLASH

    .bss (NOLOAD) : { _sbss = .; *(.bss*) *(COMMON) _ebss = .; } > RAM
}
```

| Part | Meaning |
|------|---------|
| `MEMORY` | The rooms of the floor plan: start address and size, from the [memory map](../02-microcontroller-basics/architecture.md#the-memory-map). `r`, `w`, `x` mean read, write, execute |
| `_estack = ...` | Defines a symbol: the end of RAM, `0x2000 0000 + 128 KB = 0x2002 0000` |
| `.isr_vector` first | The vector table must be at the very start of flash, where the CPU looks for it |
| `KEEP(...)` | Never remove this, even with `--gc-sections`. No code calls the vector table, so without `KEEP` the linker would throw it away as unused |
| `*(.text*)` | Collect the `.text` sections of **all** object files here |
| `> FLASH` | Place this section in flash |
| `> RAM AT > FLASH` | **Runs** in RAM, but is **stored** in flash. Exactly what `.data` needs |
| `.` | The current address while the linker fills a section. `_sdata = .;` records it |
| `NOLOAD` | `.bss` takes space in RAM, but nothing is stored in flash: it is only zeros |
| `ENTRY(...)` | The start point, written into the ELF file for debuggers and flashing tools |

### Two addresses for `.data`

```text
FLASH  0x0800 0000                                 RAM  0x2000 0000
       ┌───────────────┐                                ┌───────────────┐
       │ vector table  │                     _sdata ──► │ .data         │
       ├───────────────┤                                │ speed = 10    │
       │ .text         │                     _edata ──► ├───────────────┤
       │ .rodata       │                     _sbss  ──► │ .bss          │
       ├───────────────┤        copied by               │ count = 0     │
_sidata│ speed = 10    │ ─────── Reset_Handler ───────► ├───────────────┤
       └───────────────┘                     _ebss  ──► │ free / heap   │
                                                        │       ...     │
                                                        │ stack  ▲      │
                                                        └───────────────┘ ◄── _estack
                                                                          0x2002 0000
```

The value `10` must survive a power cycle, so it is stored in flash (the **load address**, `_sidata`). The program needs to change `speed`, so it lives in RAM (the **run address**, `_sdata`). The startup code copies it from one to the other before `main()`.

### The linker script in a CubeMX project

CubeMX generates `STM32F446RETX_FLASH.ld`. It is longer, because it also handles the C library, C++, and alignment details, but it has the same parts: `MEMORY`, the same section names, and the same symbols. Two lines near the top are worth knowing:

```text
_Min_Heap_Size = 0x200;   /* required amount of heap  */
_Min_Stack_Size = 0x400;  /* required amount of stack */
```

These don't set the size of the stack. They make the linker **fail** if less free RAM than 512 bytes of heap plus 1 KB of stack remains, so you notice early when global variables fill the RAM.

---

## The Map File

With `-Wl,-Map=firmware.map`, the linker writes a report of where everything ended up. CubeIDE creates it automatically in the `Debug` folder. The map file is long, but you will mostly search it for a name.

A quicker view is the symbol list, sorted by address. Here it is for the bare-metal blink example (`arm-none-eabi-nm -n build/blink.elf`, shortened):

```text
08000040 t delay
08000058 T main
08000098 T Default_Handler
0800009c T Reset_Handler
080000dc A _sidata
20020000 R _estack
```

What you can read from it:

- The vector table occupies `0x0800 0000` to `0x0800 003F` (16 entries × 4 bytes), so the code starts at `0x0800 0040`.
- `Reset_Handler` is at `0x0800 009C`, matching the vector table entry `0x0800 009D`.
- `_sidata` is at `0x0800 00DC`, 220 bytes after the start of flash: the end of the program, where the `.data` values would be stored.
- `t` (lowercase) means that the symbol is local to its file: `delay` is a `static` function.

The map file adds the size of every function and variable, and which object file it came from. When flash or RAM is full, it shows you **who** is using it.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| An interrupt never calls your handler, and the program hangs in `Default_Handler` | The handler's name doesn't match the vector table exactly, for example `USART2_IRQhandler` |
| A global variable has a wrong value at the start of `main()` | The startup code was changed, or `.data` isn't placed `> RAM AT > FLASH` |
| `region 'RAM' overflowed` | Global arrays are larger than the RAM, or `_Min_Stack_Size` and `_Min_Heap_Size` no longer fit |
| The vector table is missing in the ELF file, and the board does nothing | `KEEP` was removed from the linker script, and `--gc-sections` discarded the table |
| HardFault on the first `float` operation | The FPU wasn't switched on, because `SystemInit()` isn't called |
| The program works after flashing, but not after a power cycle | Code relies on RAM content from the previous run, instead of initializing it |

---

## Try It Yourself

1. Read the first two words at `0x0800 0000` on your board with CubeProgrammer. Which stack address and which reset handler address do you get?
2. Why is the initial stack pointer `0x2002 0000` and not `0x2001 FFFF`? (Hint: the Cortex-M decrements SP before it stores a value.)
3. Add `int speed = 10;` and `int count;` as global variables to the bare-metal example, and use them in `main()`. How do `data` and `bss` change in the `size` output?
4. Find `startup_stm32f446xx.s` in a CubeMX project. Find the line that calls `main`, and the weak definition of `USART2_IRQHandler`.
5. In the map file of a CubeMX project, find the address of `main` and the size of `HAL_GPIO_Init`.

---

⬅️ [Previous: The Build Process](build-process.md) | [⬆️ Toolchain & Setup](README.md) | [Next: Flashing the Board](flashing.md) ➡️
