# Number Systems

Datasheets describe hardware in binary and hexadecimal, while people think in decimal. This lesson shows you how to move between the three, so that an address like `0x40020000` or a register value like `0xA8000000` stops looking like a secret code.

## Topics Covered

- Decimal, binary, and hexadecimal
- Converting between them
- Writing and printing them in C
- Bits, bytes, and words
- Signed numbers and two's complement

## In Simple Terms

Number systems are **different languages for the same amount**. Twelve eggs are still twelve eggs whether you write `12`, `0b1100`, or `0xC`. **Binary** is the chip's own language, and **hexadecimal** is shorthand for it: each hex digit stands for exactly four bits.

**Example:** the address `0x40020000` is much easier to read and check than the same number written as 32 ones and zeros.

---

## Three Ways to Write a Number

In every system, the position of a digit decides what it is worth. Only the **base** changes:

| System | Base | Digits | Each position is worth |
|--------|------|--------|------------------------|
| Decimal | 10 | `0`–`9` | 1, 10, 100, 1000, ... |
| Binary | 2 | `0`, `1` | 1, 2, 4, 8, 16, ... |
| Hexadecimal (hex) | 16 | `0`–`9`, `A`–`F` | 1, 16, 256, 4096, ... |

Hex needs sixteen digits, so after 9 it continues with letters: `A` is 10 and `F` is 15.

This is the most useful table in this lesson. You will soon know it by heart:

| Decimal | Binary | Hex | | Decimal | Binary | Hex |
|---------|--------|-----|-|---------|--------|-----|
| 0 | `0000` | `0` | | 8 | `1000` | `8` |
| 1 | `0001` | `1` | | 9 | `1001` | `9` |
| 2 | `0010` | `2` | | 10 | `1010` | `A` |
| 3 | `0011` | `3` | | 11 | `1011` | `B` |
| 4 | `0100` | `4` | | 12 | `1100` | `C` |
| 5 | `0101` | `5` | | 13 | `1101` | `D` |
| 6 | `0110` | `6` | | 14 | `1110` | `E` |
| 7 | `0111` | `7` | | 15 | `1111` | `F` |

---

## Converting Between Them

### Binary to decimal

Add up the positions that contain a `1`:

```text
Position value:  128  64  32  16   8   4   2   1
Binary:            1   0   1   0   0   1   0   1

128 + 32 + 4 + 1 = 165
```

### Decimal to binary

Go through the position values from large to small. If the value fits into what is left, write `1` and subtract it. Otherwise write `0`. For 165:

```text
128 fits    -> 1    (165 - 128 = 37 left)
 64 doesn't -> 0
 32 fits    -> 1    (37 - 32 = 5 left)
 16 doesn't -> 0
  8 doesn't -> 0
  4 fits    -> 1    (5 - 4 = 1 left)
  2 doesn't -> 0
  1 fits    -> 1    (0 left)

Result: 10100101
```

### Binary to hex and back

This is the conversion you will use most, and the easiest. Split the binary number into groups of four, **starting from the right**, and replace each group using the table:

```text
1010 0101
  A    5     ->  0xA5
```

To go back, replace each hex digit with its four bits:

```text
0x3C  ->  3 = 0011, C = 1100  ->  00111100
```

### Hex to decimal

Multiply each digit by the value of its position:

```text
0xA5 = 10 × 16 + 5 × 1 = 165
```

> 💡 For larger numbers, use your computer's calculator in programmer mode. Do the four-bit groups by hand, though: you will need them whenever you read a datasheet.

---

## Number Systems in C

| You write | Meaning |
|-----------|---------|
| `165` | Decimal |
| `0xA5` | Hexadecimal |
| `0b10100101` | Binary (standard since C23, and supported by GCC for much longer) |

The compiler turns all three into the same value. Use whichever makes your intention clear: hex for addresses and register values, decimal for quantities such as a delay in milliseconds.

```c
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    uint8_t a = 165;
    uint8_t b = 0xA5;

    printf("decimal: %d\n", a);
    printf("hex:     0x%02X\n", a);
    printf("equal:   %s\n", (a == b) ? "yes" : "no");

    return 0;
}
```

```text
decimal: 165
hex:     0xA5
equal:   yes
```

`%02X` means "hex, at least two digits, fill with zeros", so 5 is printed as `05`.

> ⚠️ A number that starts with `0` is **octal** (base 8) in C. `010` is 8, not 10. Don't add leading zeros to make decimal numbers line up.

---

## Bits, Bytes, and Words

| Name | Size | Hex digits | Largest unsigned value |
|------|------|------------|------------------------|
| Bit | 1 bit | – | 1 |
| Byte | 8 bits | 2 | `0xFF` = 255 |
| Half-word | 16 bits | 4 | `0xFFFF` = 65 535 |
| Word | 32 bits | 8 | `0xFFFFFFFF` = 4 294 967 295 |

The size of a **word** depends on the processor. On the STM32's Arm Cortex-M4 core, it is 32 bits.

**Bits are numbered from the right, starting at 0.** The rightmost bit is the least significant bit (**LSB**), and the leftmost one is the most significant bit (**MSB**):

```text
Bit number:   7   6   5   4   3   2   1   0
Value:        1   0   1   0   0   1   0   1
              ^                           ^
             MSB                         LSB
```

When a datasheet says "set bit 5", it means the sixth bit from the right.

With *n* bits you can write 2ⁿ different values. That is why a 12-bit ADC gives 4096 different readings, from 0 to 4095.

### Reading addresses

Every byte of memory has its own address. The STM32F446RE has 512 KB of flash, which starts at address `0x08000000`:

```text
512 KB = 512 × 1024 bytes = 524 288 bytes = 0x80000 bytes

First byte:  0x08000000
Last byte:   0x08000000 + 0x80000 - 1 = 0x0807FFFF
```

With a little practice, you can tell from an address what it belongs to. On this chip, `0x0800....` is flash, `0x2000....` is RAM, and `0x4002....` contains the GPIO ports.

---

## Signed Numbers and Two's Complement

A byte has only ones and zeros, with no place for a minus sign. Processors therefore use **two's complement**: the highest bit counts as a **negative** value, and all other bits count as usual.

```text
Position value: -128  64  32  16   8   4   2   1
Binary:            1   1   1   1   1   0   1   1

-128 + 64 + 32 + 16 + 8 + 2 + 1 = -5
```

To make a number negative, **flip all the bits and add 1**:

```text
 5          = 00000101
flip        = 11111010
add 1       = 11111011  = -5
```

The bits themselves don't say whether they are signed. The **type** decides how they are read:

```c
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    uint8_t raw = 0xFB;
    int8_t as_signed = (int8_t)raw;

    printf("as uint8_t: %d\n", raw);
    printf("as int8_t:  %d\n", as_signed);

    return 0;
}
```

```text
as uint8_t: 251
as int8_t:  -5
```

This is not just theory. Many sensors send negative values in two's complement. If you store a temperature of -5 °C in an unsigned variable, you may read 251 °C instead.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| A sensor shows 251 °C on a cold day | A signed value was stored in an unsigned type |
| `010` behaves like 8 | A leading zero means octal in C |
| You changed the wrong bit | You started counting at 1. Bit numbers start at 0 |
| A hex conversion is wrong | The groups of four were formed from the left instead of the right |
| "Write 10 to this field" gives a strange result | The datasheet meant binary `10` (decimal 2). Check which base the table uses |

---

## Try It Yourself

Do these by hand first, then check them with a calculator in programmer mode.

1. Convert `0b11010110` to hex and to decimal.
2. Convert 200 to binary and to hex.
3. Which bits are set in `0x21`? Give their bit numbers.
4. What is -1 as an 8-bit two's complement number, in hex? What about -128?
5. The STM32F446RE has 128 KB of RAM starting at `0x20000000`. What is the address of the last byte?
6. Change the last program so that `raw` is `0x80`. Predict both lines before you run it.

---

⬅️ [Previous: C Basics for Embedded](c-basics.md) | [⬆️ Prerequisites](README.md) | [Next: Bitwise Operations](bitwise-operations.md) ➡️
