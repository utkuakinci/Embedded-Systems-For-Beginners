# Bitwise Operations

A single 32-bit register often controls 16 or more different things. To switch on one LED, you must change exactly one bit and leave all the others as they are. This lesson teaches the handful of patterns that do this. You will use them in almost every firmware project.

## Topics Covered

- AND, OR, XOR, NOT, and shifts
- Bit masks
- Set, clear, toggle, and test patterns
- Working with multi-bit fields

## In Simple Terms

A register is a **row of light switches**, and a **mask** is a piece of cardboard with holes cut in it: you can only reach the switches under the holes. **OR** turns the chosen switches on, **AND** with an inverted mask turns them off, and **XOR** flips them. All the other switches stay as they were.

**Example:** `value |= (1U << 5)` turns on switch number 5 and leaves the other 31 alone.

---

## The Operators

Bitwise operators work on each pair of bits separately:

| A | B | `A & B` (AND) | `A \| B` (OR) | `A ^ B` (XOR) |
|---|---|---|---|---|
| 0 | 0 | 0 | 0 | 0 |
| 0 | 1 | 0 | 1 | 1 |
| 1 | 0 | 0 | 1 | 1 |
| 1 | 1 | 1 | 1 | 0 |

In words:

- **AND** is 1 only if **both** bits are 1.
- **OR** is 1 if **at least one** bit is 1.
- **XOR** is 1 if the bits are **different**.
- **NOT** (`~`) has only one input and flips every bit.

An example with whole bytes:

```text
  1100 1010        1100 1010        1100 1010
& 0000 1111      | 0000 1111      ^ 0000 1111
-----------      -----------      -----------
  0000 1010        1100 1111        1100 0101
```

> ⚠️ Don't confuse `&` with `&&`, or `|` with `||`. The double versions are **logical** operators: they treat each side as simply true or false. `4 & 2` is 0, but `4 && 2` is 1 (true).

### Shifts

`<<` moves all bits to the left, and `>>` moves them to the right:

```text
0000 0001 << 5  =  0010 0000
0010 0000 >> 5  =  0000 0001
```

Bits pushed over the edge are lost, and for unsigned values zeros move in on the other side. Each shift to the left doubles the value, as long as no bits are lost.

---

## Bit Masks

A **mask** is a number with a `1` at every position you are interested in. You build it by shifting a 1 into place:

```c
#define LED_PIN   5U
#define LED_MASK  (1U << LED_PIN)   /* 0010 0000 = 0x20 */
```

`1U << 5` reads as "a 1 at bit position 5", which is easier to check against a datasheet than `0x20` or `32`.

For several bits, combine masks with OR:

```c
#define BOTH_LEDS  ((1U << 5) | (1U << 2))   /* 0010 0100 = 0x24 */
```

> 💡 Always write `1U`, not `1`. A plain `1` is a signed `int`, and shifting it into the sign bit (`1 << 31`) is not properly defined in C.

---

## The Four Patterns

Learn these four lines, and you can control any bit:

| Goal | Code | Why it works |
|------|------|--------------|
| **Set** bit n to 1 | `reg \|= (1U << n);` | OR with 1 gives 1; OR with 0 changes nothing |
| **Clear** bit n to 0 | `reg &= ~(1U << n);` | AND with 0 gives 0; AND with 1 changes nothing |
| **Toggle** bit n | `reg ^= (1U << n);` | XOR with 1 flips; XOR with 0 changes nothing |
| **Test** bit n | `if (reg & (1U << n))` | Everything except bit n becomes 0 |

Clearing looks the most complicated, so here it is step by step for bit 5:

```text
(1U << 5)    0010 0000    a hole at bit 5
~(1U << 5)   1101 1111    inverted: everything except bit 5

reg          1010 0101
& mask       1101 1111
             ---------
result       1000 0101    bit 5 is now 0, the rest is unchanged
```

Here are all four in one program:

```c
#include <stdint.h>
#include <stdio.h>

void print_bits(const char *label, uint8_t value)
{
    printf("%-10s", label);
    for (int bit = 7; bit >= 0; bit--)
    {
        printf("%d", (value >> bit) & 1);
    }
    printf("  0x%02X\n", value);
}

int main(void)
{
    uint8_t reg = 0x81;
    print_bits("start", reg);

    reg |= (1U << 5);
    print_bits("set 5", reg);

    reg &= ~(1U << 0);
    print_bits("clear 0", reg);

    reg ^= (1U << 7);
    print_bits("toggle 7", reg);

    if (reg & (1U << 5))
    {
        printf("bit 5 is set\n");
    }

    return 0;
}
```

```text
start     10000001  0x81
set 5     10100001  0xA1
clear 0   10100000  0xA0
toggle 7  00100000  0x20
bit 5 is set
```

Look at the columns: each step changes exactly one bit.

### The mistake everyone makes once

```c
reg = (1U << 5);    /* Wrong: sets bit 5 and clears all the others */
reg |= (1U << 5);   /* Right: sets bit 5 and keeps all the others  */
```

If the register controls 16 pins, the first line switches off the other 15.

---

## Multi-Bit Fields

Some settings need more than one bit. On the STM32F446RE, for example, the register `GPIOA->MODER` uses **two** bits per pin to choose its mode:

| Bits | Mode |
|------|------|
| `00` | Input |
| `01` | Output |
| `10` | Alternate function (e.g. UART or PWM) |
| `11` | Analog |

Pin 0 uses bits 1 and 0, pin 1 uses bits 3 and 2, and so on. Pin 5 therefore starts at bit 5 × 2 = 10 and uses bits 11 and 10.

You can't simply OR the new value in, because old ones would remain: `10 | 01` gives `11`, which is analog mode and not output. Instead, **clear the field first, then set it**:

```c
#include <stdint.h>
#include <stdio.h>

#define PIN          5U
#define FIELD_POS    (PIN * 2U)
#define FIELD_MASK   (3U << FIELD_POS)   /* 3 = binary 11: two bits wide */
#define MODE_OUTPUT  1U

int main(void)
{
    uint32_t moder = 0xA8000800;   /* Pin 5 is in mode 10 (alternate function) */

    uint32_t mode = (moder & FIELD_MASK) >> FIELD_POS;
    printf("before: 0x%08X, mode %u\n", (unsigned)moder, (unsigned)mode);

    moder &= ~FIELD_MASK;                  /* 1. Clear the field */
    moder |= (MODE_OUTPUT << FIELD_POS);   /* 2. Write the new value */

    mode = (moder & FIELD_MASK) >> FIELD_POS;
    printf("after:  0x%08X, mode %u\n", (unsigned)moder, (unsigned)mode);

    return 0;
}
```

```text
before: 0xA8000800, mode 2
after:  0xA8000400, mode 1
```

The three steps to remember:

| Goal | Code |
|------|------|
| **Read** a field | `(reg & MASK) >> POS` |
| **Clear** a field | `reg &= ~MASK` |
| **Write** a field | Clear it, then `reg \|= (value << POS)` |

The program uses an ordinary variable, so you can run it on your computer. On the board, the same lines work on the real register.

---

## A Look Ahead: Read-Modify-Write

`reg |= mask` looks like one step, but the processor does three:

```mermaid
flowchart LR
    R["Read<br/>the register"] --> M["Modify<br/>the bit"] --> W["Write<br/>it back"]
```

If an interrupt changes the same register between the read and the write, its change is lost. For GPIO outputs, the STM32 therefore offers a special register, `BSRR`, that sets or clears pins with a single write. You will meet it in [GPIO Output](../04-gpio-and-interrupts/gpio-output.md).

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| Other pins change too | `=` was used instead of `\|=` or `&=` |
| `if (reg & MASK == 0)` behaves strangely | `==` is evaluated before `&`. Write `if ((reg & MASK) == 0)` |
| `if ((reg & MASK) == 1)` is never true | The result is the mask's value (e.g. `0x20`), not 1. Compare with `!= 0` |
| A field has an unexpected value | It wasn't cleared before the new value was set |
| A macro gives a wrong result | Parentheses are missing. Write `(1U << 5)`, not `1U << 5` |
| A condition is true when it shouldn't be | `&&` was used instead of `&` |

---

## Try It Yourself

Work with an 8-bit value on paper first, then check it with `print_bits`.

1. Start with `0x0F`. Set bit 7, clear bit 1, and toggle bit 3. What is the result in hex?
2. Write one line that sets bits 2 and 6 at the same time, and another that clears both.
3. Write the functions `set_bit`, `clear_bit`, and `is_bit_set` for a `uint32_t`. Which of them need a pointer?
4. Extend the `MODER` program so that pin 5 is set to analog mode. Which value do you expect in hex?
5. Write a function that counts how many bits are set in a `uint32_t`. Hint: test the lowest bit, then shift to the right.

---

⬅️ [Previous: Number Systems](number-systems.md) | [⬆️ Prerequisites](README.md)
