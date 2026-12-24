# Debugging with GDB

When a program misbehaves, the first idea is often to add `printf`s and flash again, and again. A debugger is faster: it stops the chip at any line, shows every variable and register, and can even stop the moment something writes to a variable. This lesson explains how the debugger reaches inside the STM32, uses breakpoints, stepping, watchpoints, and the call stack in GDB and in STM32CubeIDE, and shows what optimization does to the picture you see.

## Topics Covered

- Breakpoints and stepping
- Inspecting variables and registers
- Watchpoints
- The call stack
- What optimization does to debugging

## In Simple Terms

A debugger is the **pause button and magnifying glass** for your program. A **breakpoint** says "stop when you get here", and a **watchpoint** says "stop when someone changes what's in this jar". The outside world doesn't pause with you, though: a motor may keep turning while your code stands still.

**Example:** a counter has a wrong value. You put a watchpoint on it, and the program stops right after the line that changes it.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | The ST-LINK on the board is the debug probe |
| STM32CubeIDE, or GDB with a GDB server | See below |

The code in this lesson comes from the [GDB practice example](../examples/12-gdb-practice/README.md): a program with a hidden bug.

---

## How the Debugger Reaches the Chip

```mermaid
flowchart LR
    GDB["GDB<br/>(or CubeIDE's debug view)"] -- "TCP, GDB protocol" --> S["GDB server<br/>(OpenOCD or ST-LINK GDB server)"]
    S -- USB --> L["ST-LINK<br/>on the Nucleo"]
    L -- "SWD: SWDIO, SWCLK" --> C["Debug logic<br/>inside the Cortex-M4"]
```

- The Cortex-M4 has **debug hardware built in**. It can halt the core, read and write any register and memory address, and compare addresses (RM0390, chapter 33).
- **SWD** (serial wire debug) connects it to the outside with two wires: SWDIO on PA13 and SWCLK on PA14 (RM0390, 33.4.1). That is why those pins must stay untouched in your program.
- The **ST-LINK** translates between USB and SWD.
- A **GDB server** speaks the GDB protocol on a TCP port and drives the ST-LINK. **GDB** connects to it.

STM32CubeIDE runs all of this for you when you press Debug. Underneath, it is the same chain.

The breakpoints and watchpoints are hardware comparators, so there are only a few of them (RM0390, 33.12 and 33.13):

| Unit | Comparators | Used for |
|------|-------------|----------|
| FPB (flash patch and breakpoint) | 6 for instruction addresses | **Breakpoints** in flash |
| DWT (data watchpoint and trace) | 4 | **Watchpoints**, and a cycle counter |

> 💡 Set a seventh breakpoint in code that runs from flash and the debugger refuses or complains. Delete the ones you no longer need.

---

## Starting GDB

With CubeIDE, press the bug icon and skip to the next section: every command below has a button or a view there.

From the command line, start a GDB server first. With OpenOCD:

```bash
openocd -f board/st_nucleo_f4.cfg       # listens for GDB on port 3333
```

Then, in a second terminal, in the example's folder:

```bash
arm-none-eabi-gdb build/gdb_practice.elf
```

```text
(gdb) target extended-remote localhost:3333    connect to the GDB server
(gdb) monitor reset halt                       reset the chip and stop it
(gdb) load                                     flash the ELF file
(gdb) break main                               stop at main()
(gdb) continue                                 run
```

GDB reads the **ELF file**, not the `.bin`: the ELF contains the debug information that `-g3` adds, so GDB knows which address belongs to which line and where each variable lives ([The Build Process](../03-toolchain-and-setup/build-process.md)).

> ⚠️ GDB, the ELF file, and the chip must match. If you change the code and rebuild without flashing (`load`), GDB shows lines that don't fit what the chip is running.

---

## Breakpoints and Stepping

| GDB | CubeIDE | What it does |
|-----|---------|--------------|
| `break main.c:85` | Double-click left of line 85 | Stop when this line is reached |
| `break copy_text` | | Stop at the start of a function |
| `info breakpoints`, `delete 2` | Breakpoints view | List and remove |
| `continue` (`c`) | Resume (F8) | Run until the next breakpoint |
| `next` (`n`) | Step Over (F6) | Run one line; a function call counts as one line |
| `step` (`s`) | Step Into (F5) | Run one line; go into a called function |
| `finish` | Step Return (F7) | Run until the current function returns |
| Ctrl+C | Suspend | Stop wherever the program is |

A breakpoint can have a **condition**: `break main.c:60 if i == 8` stops only when `i` is 8, for example at the step of a loop that misbehaves.

> ⚠️ When the CPU stops, only the CPU stops. Timers keep counting, the UART keeps receiving (and overruns), and PWM keeps driving the motor. `DBGMCU_APB1_FZ` and `DBGMCU_APB2_FZ` can freeze some timers and watchdogs while the core is halted (RM0390, 33.16.4 and 33.16.5). A motor controller needs a plan for what happens when you hit a breakpoint.

---

## Inspecting Variables and Registers

| GDB | CubeIDE | Shows |
|-----|---------|-------|
| `print settings` | Variables / Expressions view | A variable, struct, or expression |
| `print/x settings.blink_ms` | Right-click → Number Format → Hex | In hexadecimal |
| `display toggles` | Expressions view | Prints it again at every stop |
| `x/12xb &settings` | Memory view | 12 bytes from that address, in hex |
| `info registers` | Registers view | r0 to r12, sp, lr, pc, xpsr |
| `print/x *(uint32_t *)0x40020014` | Memory view, or SFRs view | A peripheral register, here `GPIOA_ODR` |

The **SFRs** view in CubeIDE shows every peripheral register by name, decoded into bit fields. It is the fastest way to check that a peripheral is configured the way you think: is `GPIOAEN` really 1? Is the pin really in alternate function mode?

**Live Expressions** (CubeIDE) update while the program runs, without stopping it: the debugger reads memory in the background. The examples in this guide use this to show counters like `toggles`.

---

## Watchpoints

A watchpoint stops the program when a memory location is written (`watch`), read (`rwatch`), or either (`awatch`). It is the right tool for "who changed this variable?".

Here is the hunt in the [practice example](../examples/12-gdb-practice/README.md). LD2 should blink every 500 ms, but it lights once and then nothing happens.

**1. Pause and look.**

```text
(gdb) continue
^C
Program received signal SIGINT, Interrupt.
wait_ms (ms=3552308) at main.c:69
(gdb) print settings
$1 = {name = "NUCLEO-F", blink_ms = 3552308}
```

The program isn't frozen: it is waiting 3 552 308 ms, almost an hour. Someone wrote `blink_ms`.

**2. Watch it.**

```text
(gdb) monitor reset halt
(gdb) break main
(gdb) continue
(gdb) watch settings.blink_ms
Hardware watchpoint 2: settings.blink_ms
(gdb) continue

Hardware watchpoint 2: settings.blink_ms
Old value = 500
New value = 308
copy_text (destination=0x20000000 <settings> "...", source=0x... "NUCLEO-F446") at main.c:55
```

The DWT compared every write against the address of `blink_ms` and stopped the CPU right after the write in line 54. Only the lowest byte has changed so far: 500 is 0x1F4, and 0x34 (`'4'`) replaced 0xF4, giving 0x134 = 308. Continue twice more to see `'4'` and `'6'` arrive. The final `'\0'` writes a 0 over a 0, and GDB's `watch` only reports writes that change the value.

**3. Who called it?**

```text
(gdb) bt
#0  copy_text (destination=..., source=... "NUCLEO-F446") at main.c:55
#1  set_name (name=... "NUCLEO-F446") at main.c:62
#2  main () at main.c:85
```

**4. Understand it.** `name` has room for 8 characters. `"NUCLEO-F446"` has 11 plus the final `'\0'`. `copy_text()` never checks the size, so the last four bytes, `'4'`, `'4'`, `'6'`, and `'\0'`, land in `blink_ms`. In hex, 3 552 308 is 0x0036 3434: the bytes 0x34, 0x34, 0x36, 0x00 from the lowest one up, which is `"446"` in ASCII. CI confirms the layout: `settings` is 12 bytes at 0x2000 0000, so `blink_ms` starts at 0x2000 0008, right behind `name`.

(The values in the session above follow from the bug and the memory layout. The exact text GDB prints, and some addresses, may look a little different on your screen.)

> 💡 This is a **buffer overflow**, one of the most common bugs in C. It doesn't crash. It quietly changes a neighbour, and the symptom shows up far away from the cause. Without a watchpoint, you would be searching in `wait_ms()`.

Watchpoints watch addresses, not names. A watchpoint on a local variable becomes meaningless once its function returns and the stack space is reused.

---

## The Call Stack

`bt` (backtrace) in GDB, or the **Debug** view in CubeIDE, lists the chain of function calls that led to the current line. `frame 1` switches to the caller, and `print` then shows the caller's variables:

```text
(gdb) frame 1
#1  set_name (name=0x... "NUCLEO-F446") at main.c:62
(gdb) print name
$2 = 0x... "NUCLEO-F446"
```

The debugger rebuilds this chain from the stack, using information that the compiler put into the ELF file. Inside an interrupt handler, the chain usually ends at the handler, because the CPU, not a function call, started it. After a HardFault, the [HardFaults lesson](hardfault.md) shows how to find the way back by hand.

---

## What Optimization Does to Debugging

The examples are built with `-Og -g3`. With `-O2` or `-Os`, the debugger still works, but the picture gets strange:

| You see | Because the compiler |
|---------|----------------------|
| `<optimized out>` instead of a value | Kept the variable only in a register, which has been reused |
| Stepping jumps back and forth between lines | Reordered instructions from different lines |
| A breakpoint can't be set on a line, or is moved | Removed the code or merged it with other code |
| A function never appears in the call stack | Inlined it into its caller |
| A loop runs "too fast" to step through | Unrolled it or computed the result in advance |

`-Og` optimizes only in ways that keep the debug view honest ([The Build Process](../03-toolchain-and-setup/build-process.md)). Use it while developing, and test the final build with the optimization you ship.

> ⚠️ A bug that appears only with `-O2` is usually a bug in your code that `-Og` happened to hide, very often a missing `volatile` on a variable shared with an interrupt or with hardware.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The debugger can't connect | A program reconfigured PA13/PA14, or the chip is in Stop/Standby mode: connect under reset |
| The source lines don't match what happens | The ELF was rebuilt but not flashed, or the wrong ELF is loaded |
| Variables show `<optimized out>` | Built with `-O2`/`-Os`: debug with `-Og` |
| No more breakpoints can be set | All 6 FPB comparators are used |
| The UART loses data after a breakpoint | The peripheral kept running while the CPU was halted |
| The watchpoint never triggers | It watches a stack address that is no longer valid, or the write comes from the DMA, which the DWT doesn't see |
| The program works in the debugger but not without it | Timing: the debugger slows things down or keeps clocks running in low-power modes |

---

## Try It Yourself

1. Do the hunt in the [practice example](../examples/12-gdb-practice/README.md), in GDB or CubeIDE. Then fix `copy_text()` so that it takes the destination size.
2. Set a conditional breakpoint in `copy_text()` that stops only when `i` is 8. What is `destination[i]` then?
3. Use `x/12xb &settings` before and after `set_name("NUCLEO-F446")`. Find the four bytes that changed.
4. Build the example with `-O2` (change `-Og` in [common.mk](../examples/common/common.mk) for a moment) and step through `main()`. Which variables can you no longer see?
5. In the [timer interrupt example](../examples/05-timer-interrupt/README.md), set a breakpoint in the handler and look at the call stack. Where does it end?

---

[⬆️ Debugging & Troubleshooting](README.md) | [Next: HardFaults](hardfault.md) ➡️
