# What C++ Costs

C++ has a reputation on microcontrollers: "too big, too slow". The truth is more useful: most of C++ costs nothing at all, a few features cost a little, and a few can fill a small chip on their own. This lesson sorts them, measures one of them, the virtual function, with two otherwise identical programs, and shows how to find out what any feature costs in your own build.

## Topics Covered

- Features without run-time cost
- Virtual functions
- Exceptions and RTTI
- Dynamic memory and the standard library
- Measuring with the map file

## In Simple Terms

C++ is a **buffet with price tags**. Many dishes are free, some are worth their price, and a few can empty a small wallet. A microcontroller has a small wallet, so look at the **price tag** before filling your plate.

**Example:** you build the same LED program twice, once with a plain class and once with a virtual function, and compare the sizes in the map file.

---

## Hardware Needed

None: this lesson is about the build output. The two examples blink LD2 and, optionally, an LED on D12, if you want to see that they really work.

---

## Free: Features Without Run-Time Cost

These features only exist in the compiler. The machine code is the same as what you would write by hand in C:

| Feature | Why it is free |
|---------|----------------|
| Classes, `public` / `private` | A member function is a normal function with a hidden `this` argument. Access rules are only checked by the compiler |
| Constructors and destructors | They are the setup and cleanup calls you would write anyway, called automatically |
| References | Compiled exactly like pointers |
| Namespaces, `enum class`, overloading | Only change names and type checks |
| `constexpr`, `static_assert` | Run in the compiler. `usartBrr(16000000, 115200)` becomes the constant `0x8B` ([Templates](templates.md#constexpr-calculating-at-compile-time)) |
| RAII guards | Inline constructor and destructor: the same instructions as hand-written pairs ([RAII](raii.md)) |
| Templates | No run-time cost, but one copy of the code per set of template arguments: watch flash ([Templates](templates.md#one-copy-per-version)) |

---

## A Small Price: Virtual Functions

A **virtual function** can be replaced by a derived class, and the right version is chosen at **run time**, from the object's real type:

```cpp
class Output                         // anything that can be switched on and off
{
public:
    virtual void on()  = 0;          // pure virtual: every derived class must provide it
    virtual void off() = 0;

protected:
    ~Output() = default;
};

class Led : public Output
{
public:
    void on()  override { GPIOA_BSRR = (1U << pin_); }
    void off() override { GPIOA_BSRR = (1U << (pin_ + 16U)); }
    /* ... */
};

static void blink(Output& output)    // works for Led, Relay, Buzzer, ...
{
    output.on();                     // which on()? Decided at run time
    /* ... */
}
```

### How it works

```text
 flash                                     RAM

 vtable for Led                            Led ld2
 ┌──────────────────────┐                  ┌──────────────────┐
 │ (bookkeeping)        │       ┌──────────┤ vtable pointer   │  hidden, 4 bytes
 │ address of Led::on   │ ◄─────┘          │ pin_ = 5         │
 │ address of Led::off  │                  └──────────────────┘
 └──────────────────────┘
```

- Each class with virtual functions has a **vtable** in flash: a table of function addresses.
- Each object carries a hidden **vtable pointer** to its class's table.
- A virtual call loads the vtable pointer, loads the function address from the table, and jumps there: two extra loads and an indirect call. The compiler usually can't inline it.

### Measured

[09-cost-plain](../examples/09-cost-plain/README.md) and [09-cost-virtual](../examples/09-cost-virtual/README.md) are the same program, except that the second one calls `on()` and `off()` through `Output`. GitHub Actions builds both with the same options and reports:

| | Plain class | Virtual function | Difference |
|---|---|---|---|
| Flash (`text`) | 784 bytes | 864 bytes | +80 bytes |
| RAM (`bss`) | 12 bytes | 20 bytes | +8 bytes: a 4-byte vtable pointer in each of the two objects |
| Vtables | none | `vtable for Led`: 16 bytes, `vtable for Output`: 16 bytes | +32 bytes of the 80 |

The rest of the 80 bytes are the indirect calls, the constructors that store the vtable pointers, and `__cxa_pure_virtual`: a function that must exist when a class has pure virtual functions. The example defines it itself, as an endless loop, because these examples are linked without the C++ library.

80 bytes of 512 KB is nothing. The run time cost, a few clock cycles per call, only matters in a fast interrupt handler or a tight loop.

### When is it worth it?

Virtual functions are the right tool when the choice really is made **at run time**: a configuration that selects one of several sensor types, or a list of different devices that are all updated in one loop.

If the type is known when you write the code, a **template** gives the same flexibility without the vtable:

```cpp
template <typename OutputType>
static void blink(OutputType& output)    // a separate, inlinable blink for each type
{
    output.on();
    /* ... */
}
```

---

## Expensive: Exceptions and RTTI

The examples are compiled with `-fno-exceptions` and `-fno-rtti` ([common.mk](../examples/common/common.mk)). These two switches are standard for small microcontrollers.

### Exceptions

`throw` / `try` / `catch` need:

- **Unwinding tables** for every function that might be on the stack when an exception passes, so that destructors can be run on the way up.
- A **run-time library** that searches those tables, and usually allocates memory for the exception object.

That costs flash, often several kilobytes, and an exception's timing is hard to predict: it depends on how deep the stack is. With `-fno-exceptions`, `throw` is a compiler error, and errors are reported with return values instead, as in the [drivers of module 08](../08-sensors-and-actuators/writing-a-driver.md#status-codes).

### RTTI

**Run-time type information** stores a description of every class with virtual functions, so that `dynamic_cast` and `typeid` can ask "what type is this object really?" at run time. It costs flash for every such class, and is rarely needed in firmware. With `-fno-rtti`, these type descriptions aren't generated, and `dynamic_cast` is a compiler error.

---

## Expensive: Dynamic Memory and the Standard Library

### `new` and `delete`

`new` gets memory from the **heap**, usually through `malloc`. On a microcontroller, that is a problem:

- **Fragmentation.** After many `new` and `delete` calls of different sizes, free memory is split into small pieces. A request can fail although enough memory is free in total, after days of running.
- **Failure handling.** Without exceptions, what happens when `new` fails?
- **Timing.** How long a `malloc` takes depends on the state of the heap.

The examples are linked without the C and C++ libraries, so `new` doesn't even link: `undefined reference to 'operator new(unsigned int)'`. That is on purpose. Create objects **statically** instead: as global objects, `static` locals, or members of other objects. Their size is then known at build time and visible in the map file.

### The standard library

The parts of the C++ standard library split into two groups:

| Usually fine | Usually avoided on small chips |
|--------------|-------------------------------|
| `std::array`, `std::optional`, `std::span` (C++20) | `std::vector`, `std::string`, `std::map`: use the heap |
| `<algorithm>`: `std::sort`, `std::min`, `std::max`, ... | `std::function`: may use the heap |
| `<type_traits>`, `<limits>` | `<iostream>`: tens of kilobytes |
| `<cstdint>`, `<cstddef>` | Anything that throws exceptions |

The examples in this module avoid the standard library entirely and use the C headers `<stdint.h>` and `<stddef.h>`, which come with the compiler itself.

---

## Hidden Costs

Some costs don't come from C++ at all, but are easy to trigger without noticing:

| Cause | Cost, measured in this repository's builds |
|-------|--------------------------------------------|
| A 64-bit division (`uint64_t / 1000`) | The [RAII example](../examples/09-raii-guards/README.md) needs `__udivmoddi4` from libgcc: **760 bytes**, about 40 % of its 1828 bytes of code. The Cortex-M4 can only divide 32-bit numbers in hardware |
| The constructor loop for global objects | The `.init_array` loop in the shared startup code made every example **24 bytes** larger, C examples included (for example 936 → 960 bytes for the ADC example) |
| `printf` with floating point | Several kilobytes from the C library. Not used in these examples |
| `static` local objects with constructors | Thread-safe initialization guards, unless switched off with `-fno-threadsafe-statics`, as the examples do |

libgcc is the compiler's own helper library, for operations the processor can't do in one instruction. The examples link it with `-lgcc`. Only the helpers a program really calls end up in the program.

---

## Measuring with the Map File

Don't guess, measure. Four tools come with the toolchain.

### `arm-none-eabi-size`: the totals

```text
   text    data     bss     dec     hex filename
    784       4      12     800     320 cost_plain.elf
    864       4      20     888     378 cost_virtual.elf
```

| Column | Meaning |
|--------|---------|
| `text` | Code and constants: flash |
| `data` | Initialized variables: their start values in flash, the variables in RAM |
| `bss` | Variables that start at zero: RAM only |

### The map file: where every byte comes from

Every example writes `build/<name>.map` (`-Wl,-Map=...` in [common.mk](../examples/common/common.mk)). Search it for a symbol or a section:

```text
 .rodata._ZTV3Led
                0x08000348       0x10 build/main.o
```

C++ names appear mangled: `_ZTV3Led` is "vtable for `Led`" (`_ZTV` = vtable, `3Led` = a 3-letter name). `arm-none-eabi-c++filt _ZTV3Led` turns any mangled name back into a readable one. The address and size here are the ones GitHub Actions measured for the virtual example: 16 bytes (`0x10`) at `0x08000348`.

### `arm-none-eabi-nm`: the largest symbols

```bash
arm-none-eabi-nm -S -C --size-sort build/raii_guards.elf | tail
```

`-S` prints sizes, `-C` turns mangled names into readable ones, `--size-sort` puts the largest last. This is how `__udivmoddi4` showed up as the largest function of the RAII example.

### `arm-none-eabi-objdump`: the instructions

```bash
arm-none-eabi-objdump -d -C build/cost_virtual.elf | less
```

Find `blink` and compare it with the plain version: a direct `bl` to `Led::on()` against a load from the vtable followed by `blx`, the indirect call.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| `undefined reference to '__cxa_pure_virtual'` | A class has pure virtual functions, and the C++ library isn't linked. Define the function yourself |
| `undefined reference to 'operator new(unsigned int)'` | `new` without a heap and the C++ library. Allocate statically |
| `undefined reference to '__aeabi_uldivmod'` | 64-bit division, and libgcc isn't linked |
| `undefined reference to 'memcpy'` or `'memset'` | The compiler copies or clears a larger array or struct. Without the C library, avoid large local initializers, or provide the function |
| Flash suddenly grows by kilobytes | Look for `printf`, floating point, 64-bit math, exceptions, or `<iostream>` with `nm --size-sort` |
| A class's objects are 4 bytes larger than their members | It has virtual functions: the vtable pointer |

---

## Try It Yourself

1. Build [09-cost-plain](../examples/09-cost-plain/README.md) and [09-cost-virtual](../examples/09-cost-virtual/README.md), and find both vtables in the virtual version's map file.
2. Add a third class, `InvertedLed`, which drives the pin low for "on", and blink one of each through `Output`. How much larger does the program get?
3. Rewrite `blink` in the virtual example as the template shown above, keep `Output` as it is, and compare the sizes again.
4. In the [RAII example](../examples/09-raii-guards/README.md), replace `millisecondsNow() / 1000U` with a 32-bit calculation. How many bytes do you save?
5. Build one example with `-Os` instead of `-Og` in `common.mk` and compare. Why do the examples use `-Og` anyway? (See [The Build Process](../03-toolchain-and-setup/build-process.md#optimization-levels).)

---

⬅️ [Previous: Templates](templates.md) | [⬆️ Embedded C++](README.md)
