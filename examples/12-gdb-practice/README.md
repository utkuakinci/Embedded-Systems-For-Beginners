# GDB Practice: Find the Bug

A program that should blink **LD2** every 500 ms, but doesn't. The board looks frozen, yet the CPU is running. The bug is a classic one, and the debugger finds it in a minute: a **watchpoint** stops the program right after the line that corrupts a variable.

Try to find it with the debugger before you read the code closely.

It belongs to the lesson [Debugging with GDB](../../12-debugging/gdb.md), which walks through the hunt step by step.

## Wiring

None.

## Try It

1. Flash the program. LD2 switches on once and then nothing happens.
2. Start a debug session (STM32CubeIDE, or GDB as described in the lesson) and pause the program. It is in `wait_ms()`. Look at `settings.blink_ms`: it isn't 500.
3. Restart the program, stop at `main`, and set a watchpoint on `settings.blink_ms`:

   ```text
   (gdb) watch settings.blink_ms
   (gdb) continue
   ```

4. The program stops inside `copy_text()`, and GDB shows the old and the new value. Type `bt` to see the call stack: `copy_text` ← `set_name` ← `main`, with the text that was too long.
5. Fix the bug. One way: give `copy_text()` the size of the destination and stop copying when it is full.

> 💡 The new value of `blink_ms` looks like a random large number. Write it in hex and read its bytes from the lowest one: they are ASCII characters from the end of `"NUCLEO-F446"`.

## Build and Flash

```bash
make          # build build/gdb_practice.elf
make flash    # flash with STM32CubeProgrammer
```

The program is built with `-Og -g3` like every example, so the debugger shows variables and lines correctly.

The startup code and linker script are shared by all examples in [common/](../common/README.md).

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
