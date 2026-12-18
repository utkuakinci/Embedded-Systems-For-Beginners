# The Build Process

When you click **Build** in CubeIDE, a chain of programs turns your `.c` files into one file that the chip can run. Most of the time you don't need to think about it. But when the build fails, the error message comes from one specific step of this chain, and knowing the steps tells you where to look.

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

## The Four Steps

```mermaid
flowchart LR
    C["main.c"] --> P["1. Preprocessor"]
    P --> CC["2. Compiler"]
    CC --> A["3. Assembler"]
    A --> O["main.o"]
    O2["led.o<br/>startup.o"] --> L["4. Linker"]
    O --> L
    LD["linker script"] --> L
    L --> E["firmware.elf"]
    E --> X["objcopy"]
    X --> B["firmware.bin / .hex"]
```

Steps 1 to 3 run **once for each `.c` file**, without looking at any other `.c` file. Only the linker sees the whole program.

| Step | Input | Output | What happens |
|------|-------|--------|--------------|
| 1. Preprocessor | `main.c` | C text without `#` lines | Pastes in `#include` files, replaces `#define` macros, removes comments, keeps or drops `#if` blocks |
| 2. Compiler | C text | Assembly (`.s`) | Checks the C code, optimizes it, and turns it into Cortex-M4 instructions |
| 3. Assembler | `.s` | Object file (`.o`) | Turns instructions into machine code bytes |
| 4. Linker | All `.o` files + linker script | `.elf` | Places everything at real addresses and connects the calls between files |

`arm-none-eabi-gcc` is a **driver**: it runs all these programs for you. You can stop it after any step to look at the intermediate result:

```bash
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -E main.c -o main.i   # stop after preprocessing
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -S main.c -o main.s   # stop after compiling
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -c main.c -o main.o   # stop after assembling
```

Try the first one on a file that uses a macro such as `GPIOA_ODR`: in `main.i`, the name has disappeared, and the full pointer expression with the address stands in its place.

---

## Object Files: Chapters with Blanks

Imagine a project with two files:

```c
/* led.c */
#include <stdint.h>

#define GPIOA_BSRR  (*(volatile uint32_t *)0x40020018U)

void led_on(void)
{
    GPIOA_BSRR = (1U << 5);
}
```

```c
/* main.c */
void led_on(void);    /* declaration: "this function exists somewhere" */

int main(void)
{
    led_on();
    while (1) { }
}
```

When the compiler translates `main.c`, it has never seen `led.c`. The declaration is a promise that `led_on` exists, so it writes a call with a **blank address** into `main.o` and adds a note: "fill in the address of `led_on` here".

You can see these notes with `arm-none-eabi-nm`, which lists the **symbols** (names of functions and variables) in a file:

```bash
arm-none-eabi-nm main.o
```

```text
         U led_on
00000000 T main
```

| Letter | Meaning |
|--------|---------|
| `T` | Defined here, in the code (`.text`) |
| `U` | **Undefined** here: used, but defined in another file |
| `D` / `B` | A variable in `.data` / `.bss` ([Memory: Flash & RAM](../02-microcontroller-basics/memory.md)) |

The address of `main` is still `0`, because the linker hasn't placed anything yet.

The linker collects all object files, puts each section where the linker script says, and then fills every blank with the real address. If a `U` symbol isn't defined (`T`) in any file, it stops with `undefined reference`. If two files define the same symbol, it stops with `multiple definition`.

---

## ELF, BIN, and HEX

The linker produces an **ELF** file. Two other formats are made from it with `objcopy`:

| Format | Contents | Typical use |
|--------|----------|-------------|
| `.elf` | Machine code **plus** addresses, symbol names, and debug information | Debugging and flashing from CubeIDE or CubeProgrammer |
| `.bin` | Only the raw bytes, from the first address to the last. **No addresses** | Bootloaders, drag-and-drop to the Nucleo USB drive |
| `.hex` | The bytes as text lines, each with its address and a checksum | Many programmers and production tools |

```bash
arm-none-eabi-objcopy -O binary firmware.elf firmware.bin
arm-none-eabi-objcopy -O ihex   firmware.elf firmware.hex
```

Because a `.bin` file contains no addresses, the tool that flashes it must be told where to put it: `0x0800 0000`. The `.elf` and `.hex` files know that themselves.

> 💡 The `.elf` file is much larger than the `.bin` file, but the extra information never reaches the chip. Only the code and data are flashed.

### How large is the program?

After linking, CubeIDE and the Makefile of the [bare-metal example](../examples/03-blink-bare-metal/README.md) run `arm-none-eabi-size`:

```text
   text    data     bss     dec     hex filename
    220       0       0     220      dc build/blink.elf
```

The whole blink program takes 220 bytes of flash and no global variables, out of 512 KB. A project generated by CubeMX with the HAL takes a few kilobytes for the same blink. The columns are explained in [Memory: Flash & RAM](../02-microcontroller-basics/memory.md#how-full-is-my-memory).

---

## Compiler Flags

Flags are the settings of the compiler. CubeIDE sets them in *Project → Properties → C/C++ Build → Settings*. These are the important ones for the STM32F446RE:

| Flag | Meaning |
|------|---------|
| `-mcpu=cortex-m4 -mthumb` | Produce instructions for the Cortex-M4. Cortex-M CPUs only run Thumb instructions |
| `-mfpu=fpv4-sp-d16 -mfloat-abi=hard` | Use the hardware FPU for `float` ([Inside the STM32F446RE](../02-microcontroller-basics/architecture.md)) |
| `-Wall -Wextra` | Turn on most warnings. Read them: many bugs show up as warnings first |
| `-g` / `-g3` | Add debug information, so the debugger can show your source lines and variables |
| `-O0`, `-Og`, `-O2`, `-Os` | Optimization level (below) |
| `-ffunction-sections -fdata-sections` + `-Wl,--gc-sections` | Put each function in its own section, and let the linker remove the unused ones |
| `-T linker.ld` | Use this linker script |
| `-Wl,-Map=firmware.map` | Write a **map file**: where every function and variable ended up |

### Optimization levels

| Level | Effect | Typical use |
|-------|--------|-------------|
| `-O0` | No optimization. Code does exactly what you wrote, line by line | Debugging (CubeIDE's *Debug* configuration) |
| `-Og` | Optimizations that don't get in the debugger's way | Debugging with smaller, faster code |
| `-O2` | Fast code | Performance |
| `-Os` | Small code | Most products (CubeIDE's *Release* configuration) |

Optimization can remove and reorder code. A program with a missing `volatile` often works with `-O0` and fails with `-Os`. That isn't a compiler bug: the compiler is allowed to assume that a normal variable only changes when your code changes it ([C Basics](../00-prerequisites/c-basics.md#volatile-look-every-time)).

---

## Reading the First Error Message

A build can print dozens of lines. **Fix the first error first.** Later errors are often caused by the first one, and disappear with it.

Each message tells you which step failed:

| Message looks like | Step | Typical cause |
|--------------------|------|---------------|
| `fatal error: stm32f4xx.h: No such file or directory` | Preprocessor | Wrong include path, or a typo in the file name |
| `main.c:12:5: error: 'GPIOA_ODR' undeclared` | Compiler | Missing `#define` or `#include`, or a typo. `12:5` means line 12, column 5 |
| `main.c:8:5: error: implicit declaration of function 'led_on'` | Compiler | The function is used before it is declared. Add the declaration or the header. GCC 13 and older only print a warning |
| `undefined reference to 'led_on'` | Linker | The function is declared but never defined, or its `.c` file isn't part of the build |
| `multiple definition of 'counter'` | Linker | A variable is **defined** in a header file included by two `.c` files. Define it in one `.c` file and use `extern` in the header |
| `region 'FLASH' overflowed by 1024 bytes` | Linker | The program doesn't fit into flash |

> 💡 Compiler errors have a file name and a line number. Linker errors usually don't, because the linker works with symbols, not with lines of source code. The name of the symbol is your clue.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| `undefined reference` for a function that clearly exists | Its `.c` file isn't in the project, or is excluded from the build |
| The program works in *Debug* but not in *Release* | A missing `volatile`, or code that relies on timing |
| Fixing one error makes ten new ones appear | Normal. The first error was hiding the others. Keep fixing the first one |
| Ignoring warnings | Warnings such as *unused variable* or *comparison of integer expressions of different signedness* often point to real bugs |
| Flashing a `.bin` to the wrong address | A `.bin` has no address. Use `0x0800 0000`, or flash the `.elf` instead |
| Building with your computer's `gcc` | It produces programs for your PC. Use `arm-none-eabi-gcc` |

---

## Try It Yourself

1. Build the [bare-metal example](../examples/03-blink-bare-metal/README.md) (or a CubeIDE project) and find the `text`, `data`, and `bss` values.
2. Run `arm-none-eabi-gcc -E` on `main.c` of the example. Find the line that toggles the LED in the output. What did `GPIOA_ODR` turn into?
3. Remove the definition of `led_on` from the two-file example above. Which step reports the error, and what is the message?
4. Add `int counter = 5;` to a header file, and include it from two `.c` files. What happens, and how do you fix it?
5. Build the same project with `-O0` and `-Os`. How does the `text` value change?

---

⬅️ [Previous: Installing the Tools](installation.md) | [⬆️ Toolchain & Setup](README.md) | [Next: Startup Code & Linker Script](startup-and-linker-script.md) ➡️
