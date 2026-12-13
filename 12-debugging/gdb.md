# Debugging with GDB

> 🚧 **Status:** Draft — content coming soon.

Pause a running chip and look inside.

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

[⬆️ Debugging & Troubleshooting](README.md) | [Next: HardFaults](hardfault.md) ➡️
