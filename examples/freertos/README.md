# Shared FreeRTOS Files

Used by the FreeRTOS examples of [module 10](../../10-rtos/README.md).

| File | Contents |
|------|----------|
| `kernel/` | The [FreeRTOS kernel](https://github.com/FreeRTOS/FreeRTOS-Kernel), MIT license, as a **git submodule** pinned to release V11.3.3 |
| [FreeRTOSConfig.h](FreeRTOSConfig.h) | The configuration: 16 MHz clock, 1 ms tick, 16 KB heap, interrupt priorities |
| [freertos.mk](freertos.mk) | Adds the kernel sources, the ARM_CM4F port, and `heap_4.c` to an example's build |
| [hooks.c](hooks.c) | What happens on a stack overflow or when the heap is full |

## Getting the Kernel

The `kernel/` folder stays empty until the submodule is fetched. After cloning the repository:

```bash
git submodule update --init
```

Or clone with the submodule in one step:

```bash
git clone --recurse-submodules https://github.com/utkuakinci/Embedded-Systems-For-Beginners.git
```

## Hardware Floating Point

The FreeRTOS examples are built with `-mfloat-abi=hard -mfpu=fpv4-sp-d16`, for the FPU of the Cortex-M4F. The kernel's ARM_CM4F port needs it, and CubeMX generates FreeRTOS projects the same way. The shared [startup code](../common/startup.c) switches the FPU on before `main()` when it is built this way. The other examples still use the default software floating point.
