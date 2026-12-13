# HardFaults

> 🚧 **Status:** Draft — content coming soon.

Find the line that crashed your program.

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

⬅️ [Previous: Debugging with GDB](gdb.md) | [⬆️ Debugging & Troubleshooting](README.md) | [Next: Logic Analyzer](logic-analyzer.md) ➡️
