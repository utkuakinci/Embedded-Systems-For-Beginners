# RAII

A lot of firmware comes in pairs: pull chip select low, then high again; switch interrupts off, then on again; take a lock, then give it back. Forgetting the second half causes some of the nastiest bugs, because everything works until one rare path through the code skips it. **RAII** (resource acquisition is initialization) ties the second half to the end of a scope, so the compiler can't forget it. This lesson builds two such guards: one for an SPI chip-select pin and one for a critical section.

## Topics Covered

- Constructors and destructors as a pair
- Scope-based cleanup
- An RAII guard for a chip-select pin
- An RAII guard for a critical section

## In Simple Terms

RAII is a **hotel room key card**. Put the card in the slot and the lights come on; take it with you when you leave and they go off. You can't forget the lights, because leaving the room does it for you, whichever door you use.

**Example:** a guard object pulls chip select low when it is created. When the function ends, even through an early `return`, the line goes high again.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | |
| 1 jumper wire | From D11 (MOSI) to D12 (MISO), as in the [SPI loopback example](../examples/07-spi-loopback/README.md) |

## Wiring

Connect **D11** (PA7) to **D12** (PA6) on the Arduino header CN5.

---

## The Problem: Pairs and Early Returns

A function that sends a block over SPI and stops at the first wrong byte, written in C:

```c
bool transfer_and_check(const uint8_t *data, size_t length)
{
    cs_low();

    for (size_t i = 0; i < length; i++)
    {
        if (spi_transfer(data[i]) != data[i])
        {
            return false;            /* bug: CS stays low */
        }
    }

    cs_high();
    return true;
}
```

The early `return` skips `cs_high()`. The device stays selected, and the next transfer to any other device on the bus goes wrong. The bug only shows up after the first error, which makes it hard to find.

The usual C fixes are a `cs_high()` before every `return`, or a `goto cleanup` at the end. Both work, and both depend on nobody forgetting them when the function changes later.

---

## Constructors and Destructors

A class can have a **destructor** as well as a constructor. It has the class's name with a `~` in front, and runs automatically when the object ends:

```cpp
class Example
{
public:
    Example()  { /* runs when the object is created */ }
    ~Example() { /* runs when the object goes away   */ }
};
```

A local object goes away at the end of the **scope** it was created in: the closing `}` of its block or function. That happens however the scope is left: at the end, through `return`, `break`, or `continue`.

```cpp
void f()
{
    Example a;                       // a's constructor
    {
        Example b;                   // b's constructor
        if (error) { return; }       // b's destructor, then a's destructor
    }                                // b's destructor
}                                    // a's destructor
```

Objects are destroyed in the **reverse order** of their construction. That is exactly the right order for nested resources: the last one taken is the first one given back.

RAII uses this: the constructor **acquires** something, the destructor **releases** it. The object itself is called a **guard**.

---

## A Guard for Chip Select

```cpp
class ChipSelect
{
public:
    ChipSelect()
    {
        GPIOB_BSRR = (1U << (CS_PIN + 16U));     // CS low: device selected
    }

    ~ChipSelect()
    {
        while ((SPI1_SR & (1U << 7)) != 0U) { }  // BSY: let the last bit leave first
        GPIOB_BSRR = (1U << CS_PIN);             // CS high: released
    }

    ChipSelect(const ChipSelect&) = delete;
    ChipSelect& operator=(const ChipSelect&) = delete;
};
```

The same function as above, now with the guard:

```cpp
static bool transferAndCheck(const uint8_t* data, size_t length)
{
    ChipSelect select;                           // CS low from here...

    for (size_t i = 0U; i < length; i++)
    {
        if (spiTransfer(data[i]) != data[i])
        {
            return false;                        // ...and high again here,
        }
    }
    return true;                                 // ...or here.
}
```

There is no `cs_high()` left to forget. The destructor also waits for `BSY` before raising CS, the step that is easy to miss by hand ([SPI](../07-communication/spi.md#one-transfer)). Every user of the guard gets it right automatically.

The [RAII guards example](../examples/09-raii-guards/README.md) counts constructor and destructor calls in `csLowCount` and `csHighCount`. Pull out the jumper wire, and every transfer returns early. The two counters stay equal.

### Why `= delete`?

A copy of a guard would run its destructor a second time: CS would go high in the middle of a transfer, or interrupts would be restored too early. `= delete` makes copying a compiler error. Guards are made to stay where they were created.

---

## A Guard for a Critical Section

### The problem: a 64-bit counter

The example counts milliseconds in a 64-bit variable, so that it never overflows in practice. `SysTick_Handler` increments it:

```cpp
static volatile uint64_t milliseconds;

extern "C" void SysTick_Handler()
{
    milliseconds = milliseconds + 1U;
}
```

The Cortex-M4 is a 32-bit processor. C++ doesn't promise that a 64-bit variable is read in one indivisible step, so assume that it is read as two 32-bit halves. If the interrupt hits between the two reads:

```text
milliseconds = 0x0000_0000_FFFF_FFFF

main reads the low half:    0xFFFF_FFFF
    SysTick: milliseconds = 0x0000_0001_0000_0000
main reads the high half:   0x0000_0001

main sees:                  0x0000_0001_FFFF_FFFF   ← about 50 days too far ahead
```

This is the [half-finished update](../04-gpio-and-interrupts/interrupts.md#watch-out-for-half-finished-updates) from the interrupts lesson. It happens rarely, which makes it worse: the program runs fine for weeks.

The fix is a **critical section**: switch interrupts off for the two reads, then back on.

### The guard

The Cortex-M4 has a register called **PRIMASK**. While its bit is 1, no interrupts with configurable priority run. They wait, and run as soon as PRIMASK is cleared again:

```cpp
class CriticalSection
{
public:
    CriticalSection()
    {
        __asm volatile ("mrs %0, primask" : "=r" (savedPrimask_));   // remember the old state
        __asm volatile ("cpsid i" ::: "memory");                     // interrupts off
    }

    ~CriticalSection()
    {
        __asm volatile ("msr primask, %0" :: "r" (savedPrimask_) : "memory");   // old state back
    }

    CriticalSection(const CriticalSection&) = delete;
    CriticalSection& operator=(const CriticalSection&) = delete;

private:
    uint32_t savedPrimask_;
};
```

| Instruction | Meaning |
|-------------|---------|
| `mrs r, primask` | Copy PRIMASK into a register |
| `cpsid i` | Set PRIMASK: interrupts off |
| `msr primask, r` | Write a saved value back to PRIMASK |

The `"memory"` part tells the compiler not to move memory accesses across these lines, so that the reads really happen inside the protected region.

Reading the counter is now one line plus a guard:

```cpp
static uint64_t millisecondsNow()
{
    CriticalSection guard;
    return milliseconds;             // the value is copied before the guard's destructor runs
}
```

### Why save the old state?

The destructor could simply switch interrupts on again (`cpsie i`). But if the function was called from code that had already switched them off, it would switch them on too early:

```cpp
{
    CriticalSection outer;           // interrupts off
    // ...
    millisecondsNow();               // inner guard: off (already), then restores "off"
    // ...                           // still protected
}                                    // outer: restores "on"
```

By restoring the **saved** state, guards can be nested safely.

> ⚠️ While interrupts are off, nothing else can react: a UART byte may be lost, a timer interrupt comes late. Keep critical sections as short as possible: a few instructions, never a loop that waits for hardware.

### With CMSIS

CubeIDE projects include ST's CMSIS headers, which offer the same instructions as functions:

```cpp
class CriticalSection
{
public:
    CriticalSection() : savedPrimask_(__get_PRIMASK()) { __disable_irq(); }
    ~CriticalSection() { __set_PRIMASK(savedPrimask_); }
    CriticalSection(const CriticalSection&) = delete;
    CriticalSection& operator=(const CriticalSection&) = delete;

private:
    uint32_t savedPrimask_;
};
```

---

## What Else RAII Is Good For

| Pair | Guard |
|------|-------|
| Take a mutex, give it back | A lock guard, used everywhere in [FreeRTOS](../10-rtos/README.md) code |
| Switch a peripheral's clock on, then off to save power | A clock guard |
| Note the time at the start of a block, report the time at the end | A scope timer for measuring code |
| Switch a debug pin high, then low | A pin guard to see a function's run time on an oscilloscope |

The C++ standard library is built on the same idea: `std::lock_guard` for mutexes, `std::unique_ptr` for memory.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| CS goes low and immediately high again | `ChipSelect();` without a name creates a temporary object that is destroyed at the end of the line. Write `ChipSelect select;` |
| CS goes high before the last byte has left | The destructor doesn't wait for `BSY` |
| Interrupts are switched on in the middle of a protected region | A guard was copied, or the destructor uses `cpsie i` instead of restoring the saved state |
| The 64-bit counter jumps by a huge amount once in a long while | Read without a critical section |
| UART characters get lost | A critical section is too long |

---

## Try It Yourself

1. Run the [RAII guards example](../examples/09-raii-guards/README.md) and pull out the jumper. Check that `csLowCount` and `csHighCount` stay equal.
2. Change `ChipSelect select;` to `ChipSelect();` and watch the counters and the CS pin. Explain what happens.
3. Write a `PinPulse` guard that sets a GPIO pin high in its constructor and low in its destructor. Use it to see how long `transferAndCheck` takes, with an oscilloscope or a logic analyzer.
4. Make `millisecondsNow()` work without a critical section: read the high half, the low half, then the high half again, and repeat if the two high halves differ. When is this better than a critical section?
5. Give `ChipSelect` a constructor argument: the pin to use. Now one guard class serves several SPI devices.

---

⬅️ [Previous: Classes for Hardware](classes.md) | [⬆️ Embedded C++](README.md) | [Next: Templates](templates.md) ➡️
