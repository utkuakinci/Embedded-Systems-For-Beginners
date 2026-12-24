# HardFaults

Sooner or later, every embedded program stops dead: the debugger shows it in `HardFault_Handler` or in `Default_Handler`, an endless loop, and nothing explains how it got there. A HardFault looks like a dead end, but the CPU leaves detailed evidence behind: the registers at the moment of the crash, and status registers that name the kind of fault and often the address involved. This lesson triggers faults on purpose, reads that evidence, and turns it into the line of C that caused it.

## Topics Covered

- What triggers a HardFault
- Registers saved on the stack
- The fault status registers
- Finding the faulty line
- Common causes

## In Simple Terms

A HardFault is the **emergency brake**. The CPU was ordered to do something it can't do, so normal work stops. The brake isn't the problem; it is the **evidence**. Like a flight recorder, the saved registers tell you where the program was when it happened.

**Example:** a pointer holds an invalid address. The saved program counter leads you to the code that used it.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | UART through the ST-LINK |

The code in this lesson comes from the [HardFault example](../examples/12-hardfault/README.md), which crashes in four different ways on command.

---

## What Triggers a HardFault

The Cortex-M4 has four fault exceptions (PM0214, 2.4 and Table 19):

| Fault | Typical causes |
|-------|----------------|
| **Bus fault** | Reading or writing an address where no memory or peripheral answers |
| **Usage fault** | Undefined instruction, a branch without the Thumb bit, division by zero (if trapped), an unaligned `LDM`/`LDRD` |
| **MemManage fault** | Breaking a rule of the MPU (memory protection unit), executing from a non-executable region |
| **HardFault** | A fault whose own handler is disabled, a fault inside a fault handler, a bus error while reading the vector table |

After reset, the bus, usage, and MemManage handlers are **disabled** (`BUSFAULTENA`, `USGFAULTENA`, and `MEMFAULTENA` in `SCB_SHCSR` are 0, PM0214 4.4.9). Every one of those faults is therefore **escalated** to a HardFault. That is why almost every crash on a fresh project shows up as a HardFault: the HardFault is the messenger, and the status registers say who sent it.

The examples' [startup.c](../examples/common/startup.c) makes `HardFault_Handler` a weak alias of `Default_Handler`, an endless loop. Without your own handler, a crash just stops there.

---

## Registers Saved on the Stack

When any exception starts, the CPU pushes eight registers onto the stack that was in use, the **stack frame** (PM0214, 2.3.7, Figure 12):

```text
          higher addresses
        ┌──────────┐
SP+0x1C │  xPSR    │  status flags at the moment of the fault
SP+0x18 │  PC      │  ← the instruction that faulted (or the next one)
SP+0x14 │  LR      │  ← where the faulting function was called from
SP+0x10 │  R12     │
SP+0x0C │  R3      │
SP+0x08 │  R2      │
SP+0x04 │  R1      │
SP+0x00 │  R0      │  ← SP after the CPU has pushed the frame
        └──────────┘
          lower addresses
```

With floating-point state active, the CPU adds the FPU registers above this, but the first eight words stay the same.

**Which stack?** The CPU has two stack pointers, MSP and PSP. Plain programs use only the MSP. FreeRTOS runs its tasks on the PSP. On entry, the CPU puts a special **EXC_RETURN** value into LR, and its bit 2 says which stack holds the frame: 0 = MSP, 1 = PSP (PM0214, Table 18).

The handler must read the right stack pointer **before** any C code changes the registers. So it is a few lines of assembly that pass the frame's address to a C function:

```c
__attribute__((naked)) void HardFault_Handler(void)
{
    __asm volatile ("tst   lr, #4        \n"   /* bit 2 of EXC_RETURN */
                    "ite   eq            \n"
                    "mrseq r0, msp       \n"   /* 0: the frame is on the MSP */
                    "mrsne r0, psp       \n"   /* 1: the frame is on the PSP */
                    "b     fault_report  \n"); /* r0 = first argument of fault_report() */
}

void fault_report(const uint32_t *frame)
{
    crash.pc = frame[6];
    crash.lr = frame[5];
    ...
}
```

`naked` tells the compiler not to add any code before the `asm`: no stack frame of its own, no saved registers.

---

## The Fault Status Registers

The stacked PC says **where**. The fault status registers in the system control block say **what** (PM0214, 4.4.10 to 4.4.16):

| Register | Address | Contents |
|----------|---------|----------|
| `CFSR` | 0xE000 ED28 | Configurable fault status: usage (bits 31:16), bus (15:8), and MemManage (7:0) faults |
| `HFSR` | 0xE000 ED2C | HardFault status |
| `MMFAR` | 0xE000 ED34 | The address of a MemManage fault, if `MMARVALID` |
| `BFAR` | 0xE000 ED38 | The address of a bus fault, if `BFARVALID` |

The bits you will meet most often:

| Register | Bit | Name | Meaning |
|----------|-----|------|---------|
| `HFSR` | 30 | `FORCED` | Escalated from another fault: look at `CFSR` |
| `HFSR` | 1 | `VECTTBL` | Bus error while reading the vector table |
| `CFSR` | 25 | `DIVBYZERO` | Division by zero (only with `DIV_0_TRP`) |
| `CFSR` | 24 | `UNALIGNED` | Unaligned access that isn't allowed |
| `CFSR` | 18 | `INVPC` | Bad EXC_RETURN value at the end of an exception |
| `CFSR` | 17 | `INVSTATE` | Tried to run in ARM state: a branch address without the Thumb bit |
| `CFSR` | 16 | `UNDEFINSTR` | Undefined instruction, often a jump into data |
| `CFSR` | 15 | `BFARVALID` | `BFAR` holds the address |
| `CFSR` | 12 | `STKERR` | Bus fault while pushing the frame: the stack pointer is bad, often a stack overflow |
| `CFSR` | 10 | `IMPRECISERR` | Imprecise bus fault: the stacked PC is **after** the bad access |
| `CFSR` | 9 | `PRECISERR` | Precise bus fault: the stacked PC **is** the bad access |
| `CFSR` | 7 | `MMARVALID` | `MMFAR` holds the address |
| `CFSR` | 0 | `IACCVIOL` | Instruction fetch from a forbidden region |

**Precise and imprecise.** A read must wait for its data, so a failing read is reported at the reading instruction: precise. A write is handed to a write buffer, and the CPU goes on. When the write fails a few cycles later, the CPU is already elsewhere: imprecise, no valid `BFAR`, and the stacked PC points a little after the store. Look at the instructions just before it.

> 💡 While hunting an imprecise fault, you can disable the write buffer with `DISDEFWBUF` in the auxiliary control register `ACTLR`, bit 1, at 0xE000 E008 (PM0214, 4.4.1). Every bus fault then becomes precise, at the cost of speed.

**Division by zero** doesn't fault by default: the Cortex-M4 returns a quotient of 0 (PM0214, 4.4.7). Set `DIV_0_TRP` in `SCB_CCR` to make it a usage fault, as the example does. `UNALIGN_TRP` in the same register traps all unaligned accesses.

---

## Finding the Faulty Line

The example prints the evidence over UART:

```text
*** HardFault ***
PC    = 0x080002A4
LR    = 0x0800041B
CFSR  = 0x00008200
HFSR  = 0x40000000
BFAR  = 0x30000000
```

Read it from the bottom up:

1. `HFSR = 0x40000000`: only `FORCED`. It was escalated, so look at `CFSR`.
2. `CFSR = 0x00008200`: bits 15 and 9, `BFARVALID` and `PRECISERR`. A precise bus fault.
3. `BFAR = 0x30000000`: the address that nobody answered. RM0390 Figure 2 shows that range as reserved.
4. `PC = 0x080002A4`: the instruction. Turn it into a line:

```bash
arm-none-eabi-addr2line -e build/hardfault.elf -f 0x080002A4
```

`addr2line` prints the function and the file and line. CI runs it on every build of the example, for the address of `fault_report`, and gets `fault_report` and `main.c:132`. The tool works on any address in the ELF file.

5. `LR = 0x0800041B`: run `addr2line` on it too, to find the caller. Ignore bit 0: it is the Thumb bit.

In GDB, after the crash, the same works without leaving the debugger:

```text
(gdb) print/x crash
(gdb) info line *0x080002A4
(gdb) list *0x080002A4
(gdb) disassemble 0x080002A0,0x080002B0
```

You can also search the **map file**, `build/hardfault.map`: it lists every function's address, so you can see which function contains the PC.

> ⚠️ The addresses must come from the **same** ELF file that runs on the board. After a rebuild, every address may have moved.

---

## Common Causes

| Cause | What the evidence shows |
|-------|-------------------------|
| **Invalid pointer**, for example uninitialized or a freed buffer | Precise bus fault, `BFAR` = the bad address, PC = the load or store |
| **Calling a NULL function pointer** | A branch to address 0. Bit 0 is 0, so usually `INVSTATE`, with a stacked PC of 0x0000 0000 |
| **Function pointer without the Thumb bit**, for example cast from a data address | `INVSTATE` |
| **Stack overflow** | The stack runs into `.bss` and corrupts variables first. If it runs past the start of SRAM, pushing a frame can fail with `STKERR`. Often a strange fault far away from the cause |
| **Return address overwritten** by a local buffer overflow | `UNDEFINSTR`, `INVSTATE`, or a bus fault right after a function returns, with a nonsense PC |
| **Unaligned `LDRD`/`LDM`**, for example a `uint64_t` or a struct copied from a byte buffer | `UNALIGNED`. Only `LDR`, `LDRH`, `STR`, `STRH` and their variants allow unaligned addresses (PM0214, 3.3.5) |
| **FPU instruction with the FPU off** | `NOCP`. Built with `-mfloat-abi=hard`, but CPACR not set (see [startup.c](../examples/common/startup.c)) |
| **Interrupt handler name misspelled** | Not a fault: the interrupt lands in `Default_Handler`. The [vector check in CI](../.github/workflows/build-examples.yml) exists for this reason |

> 💡 Reading a NULL pointer does **not** fault on the STM32: address 0 shows the boot memory, normally flash (RM0390, 2.3). `*(uint32_t *)0` returns the initial stack pointer. The bug hides until the value is used.

In a FreeRTOS program, check the task stacks first: `configCHECK_FOR_STACK_OVERFLOW` and the stack high-water marks from the [Tasks lesson](../10-rtos/tasks.md) catch most overflows before they become HardFaults. A fault inside a task has its frame on the **PSP**, which the handler above already handles.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The handler shows nonsense register values | It read the frame from the wrong stack (MSP instead of PSP), or C code ran before the stack pointer was read |
| The stacked PC points to an innocent store | Imprecise bus fault: the real culprit is a store just before it |
| `addr2line` prints `??:0` | The address isn't in this ELF file: a different build, or a PC in RAM, or a corrupted PC |
| The program stops in `Default_Handler`, not `HardFault_Handler` | An enabled interrupt has no handler (a name mismatch), or `HardFault_Handler` was not defined |
| A fault inside the fault handler | The handler itself used a broken stack: keep it small, and don't call complex code |
| The fault only happens without the debugger | Timing, or uninitialized memory that happens to be 0 after the debugger's reset |

---

## Try It Yourself

1. Run the [HardFault example](../examples/12-hardfault/README.md). Trigger all four faults and decode each `CFSR` value by hand with the table above.
2. For key `2`, look at the stacked PC with `arm-none-eabi-objdump -d build/hardfault.elf`. How many instructions after the store is it?
3. Enable the usage fault handler (`USGFAULTENA` in `SHCSR`) and write a `UsageFault_Handler`. Which faults now arrive there instead of in the HardFault handler, and what does `HFSR` say?
4. Add a fifth fault: call a NULL function pointer. Predict the stacked PC and `CFSR` before you try it.
5. Copy the HardFault handler into the [FreeRTOS tasks example](../examples/10-tasks/README.md) and cause a fault inside a task. Does the handler pick the PSP?

---

⬅️ [Previous: Debugging with GDB](gdb.md) | [⬆️ Debugging & Troubleshooting](README.md) | [Next: Logic Analyzer](logic-analyzer.md) ➡️
