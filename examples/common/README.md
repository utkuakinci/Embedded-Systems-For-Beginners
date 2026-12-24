# Shared Files

Files used by every example except [03-blink-bare-metal](../03-blink-bare-metal/README.md), which keeps its own copies so that it can be read on its own.

| File | Contents |
|------|----------|
| [startup.c](startup.c) | Vector table with all 113 entries, and `Reset_Handler`. Every handler is a **weak** alias of `Default_Handler`, so an example replaces one by defining a function with the same name. Before `main()`, it also calls the constructors of global C++ objects |
| [linker.ld](linker.ld) | Flash and RAM layout, as in 03-blink-bare-metal, plus the two sections C++ needs: `.init_array` and `.ARM.exidx` |
| [common.mk](common.mk) | Build rules. An example's `Makefile` sets `TARGET` and `SRCS`, then includes this file. `.c` files are compiled as C, `.cpp` files as C++. Optional: `LDSCRIPT` for its own linker script (the [bootloader](../11-bootloader/README.md) examples), `CPU`, `INCLUDES`, `LDLIBS` (the [FreeRTOS](../freertos/README.md) examples), and `COMMON` for a Makefile outside `examples/` (the [projects](../../projects/README.md)) |

How these files work is explained in [Startup Code & Linker Script](../../03-toolchain-and-setup/startup-and-linker-script.md) and [The Build Process](../../03-toolchain-and-setup/build-process.md).
