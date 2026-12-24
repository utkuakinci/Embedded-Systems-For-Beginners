# C++: LED and Button Classes

Two `Led` objects and one `Button` object, made from small C++ classes. LD2 blinks on its own, and the external LED lights up while **B1** is held. The pins are set up by the objects' constructors, before `main()` even starts.

It belongs to the lesson [Classes for Hardware](../../09-embedded-cpp/classes.md).

## Wiring

The external LED from [GPIO Output](../../04-gpio-and-interrupts/gpio-output.md#wiring):

| From | To |
|------|----|
| D12 (PA6, CN5) | 330 Ω resistor → LED anode (long leg) |
| LED cathode (short leg) | GND |

Without it, the program still runs: only LD2 blinks.

## Files

| File | Language | Contents |
|------|----------|----------|
| [gpio.hpp](gpio.hpp) | C++ | The `GpioPort` register struct, and the `Led` and `Button` classes |
| [main.cpp](main.cpp) | C++ | Three global objects and the main loop |
| [systick.h](systick.h), [systick.c](systick.c) | C | A millisecond counter. The header works for C and C++ thanks to `extern "C"` |

## Try It

- LD2 blinks twice per second.
- Hold **B1**: the external LED lights up. LD2 keeps blinking: the objects don't affect each other.

Set a breakpoint on the first line of `main()` and look at the pins: they are already outputs. In the debugger, `blinks` counts the toggles of LD2, and `buttonHeld` shows the button.

## Build and Flash

```bash
make          # build build/led_class.elf
make flash    # flash with STM32CubeProgrammer
```

The startup code and linker script are shared by all examples in [common/](../common/README.md). `.cpp` files are compiled by `arm-none-eabi-g++`.

> ✅ Built automatically by GitHub Actions. That proves that it compiles and links, not that it runs: test it on your board.
