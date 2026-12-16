# Registers

Every peripheral is controlled through **registers**: 32-bit values at fixed memory addresses. Writing to them changes the hardware, and reading them tells you its state. This lesson brings together pointers, bit operations, the memory map, and the clock: by the end, you will understand every character of the lines that switch on the board's LED.

## Topics Covered

- Memory-mapped I/O
- Reading a register description in the reference manual
- Writing a register through a pointer
- CMSIS names and the HAL

## In Simple Terms

Registers are the **switches and indicator lights on a kitchen machine**. Flipping a switch (writing a bit) changes what the machine does, and looking at a light (reading a bit) tells you its state. The **HAL** is an assistant who flips the switches for you when you say "start the oven".

**Example:** writing 1 to bit 5 of `GPIOA->ODR` drives pin PA5 high, and the board's green LED turns on.

---

## Memory-Mapped I/O

In [Inside the STM32F446RE](architecture.md#the-memory-map) you saw that peripherals have addresses, just like RAM. Each peripheral's block contains a list of registers, one after another:

```text
Address = base address of the peripheral + offset of the register
```

| Register | Base (GPIOA) | Offset | Address |
|----------|--------------|--------|---------|
| `GPIOA_MODER` | `0x4002 0000` | `0x00` | `0x4002 0000` |
| `GPIOA_IDR` | `0x4002 0000` | `0x10` | `0x4002 0010` |
| `GPIOA_ODR` | `0x4002 0000` | `0x14` | `0x4002 0014` |
| `GPIOA_BSRR` | `0x4002 0000` | `0x18` | `0x4002 0018` |

The base address comes from the datasheet's memory map, and the offset from the register description in the reference manual. Port B uses the same offsets, starting from its own base address `0x4002 0400`.

Unlike RAM, these addresses are **connected to hardware**. Writing to `GPIOA_ODR` changes the voltage on real pins.

---

## Reading a Register Description

The reference manual (RM0390) describes every register in the same format. Here is a shortened version of the output data register (section 7.4.6):

```text
GPIO port output data register (GPIOx_ODR) (x = A..H)
Address offset: 0x14
Reset value: 0x0000 0000

 31   30   ...  17   16
Res. Res.  ... Res. Res.

 15     14   ...    5     4   ...    0
ODR15  ODR14 ...  ODR5  ODR4  ...  ODR0
 rw     rw         rw    rw         rw
```

| Part | Meaning |
|------|---------|
| **Address offset** | Add this to the port's base address |
| **Reset value** | The value after power-on or reset |
| Bit numbers | 31 on the left down to 0 on the right |
| **Field names** | `ODR5` is the bit for pin 5 |
| **Res.** | Reserved. Don't change these bits: leave them at their reset value |
| **Access type** | What you may do with each bit |

| Access type | Meaning |
|-------------|---------|
| `rw` | Read and write |
| `r` | Read only. Writing has no effect |
| `w` | Write only. Reading returns 0 |
| `rc_w1` | Read, and clear the bit by writing 1 |

Some fields are wider than one bit. In `GPIOx_MODER` (section 7.4.1), every pin uses two bits, just like in the example from [Bitwise Operations](../00-prerequisites/bitwise-operations.md#multi-bit-fields). Its reset value for port A is `0xA800 0000`, because some of port A's pins are used for debugging after reset.

---

## Writing a Register Through a Pointer

The C language has no special syntax for hardware. You use a pointer to the register's address:

```c
#include <stdint.h>

#define GPIOA_ODR  (*(volatile uint32_t *)0x40020014U)
```

Read the macro from the inside out:

| Piece | Meaning |
|-------|---------|
| `0x40020014U` | A number: the address of `GPIOA_ODR` |
| `(volatile uint32_t *)` | Treat that number as the address of a 32-bit value that can change outside the program's control |
| `*( ... )` | Go to that address. You can now read and write it like a variable |

`volatile` is essential here. Without it, the compiler may decide that writing the same register twice is pointless, or that reading it again isn't necessary, and remove instructions that the hardware needs ([C Basics](../00-prerequisites/c-basics.md#volatile-look-every-time)).

### Switching on the LED with three registers

```c
#include <stdint.h>

#define RCC_AHB1ENR  (*(volatile uint32_t *)0x40023830U)   /* RCC base + 0x30 */
#define GPIOA_MODER  (*(volatile uint32_t *)0x40020000U)   /* GPIOA base + 0x00 */
#define GPIOA_ODR    (*(volatile uint32_t *)0x40020014U)   /* GPIOA base + 0x14 */

int main(void)
{
    RCC_AHB1ENR |= (1U << 0);        /* 1. Switch on the clock of GPIOA */

    GPIOA_MODER &= ~(3U << 10);      /* 2. Clear the mode field of pin 5 (bits 11:10) */
    GPIOA_MODER |=  (1U << 10);      /*    and set it to 01: output */

    GPIOA_ODR |= (1U << 5);          /* 3. Drive PA5 high: the LED turns on */

    while (1)
    {
    }
}
```

Each step depends on the previous one:

1. Without the clock, the GPIOA registers ignore all writes ([Clocks](clocks.md#enabling-a-peripherals-clock)).
2. Without output mode, the pin stays an input, and the value in `ODR` doesn't reach it.
3. Only now does writing to `ODR` change the pin.

This program is meant for the board, not for your computer. You will build and flash it in [Your First LED](../03-toolchain-and-setup/first-led.md).

### Setting a pin in one step: BSRR

`GPIOA_ODR |= (1U << 5)` is a read-modify-write: read the register, change one bit, write it back. If an interrupt changes another pin of the same port in between, that change is lost.

The **bit set/reset register** `BSRR` (section 7.4.7) avoids this. It is write-only, and every bit that you write as 1 performs an action:

| Bits | Writing 1 |
|------|-----------|
| 0 to 15 (`BS0` to `BS15`) | Sets that pin high |
| 16 to 31 (`BR0` to `BR15`) | Sets that pin low |
| Any bit written as 0 | Does nothing |

```c
#define GPIOA_BSRR  (*(volatile uint32_t *)0x40020018U)

GPIOA_BSRR = (1U << 5);          /* PA5 high. The other pins stay as they are */
GPIOA_BSRR = (1U << (5 + 16));   /* PA5 low */
```

Here, `=` is correct and `|=` isn't needed: zeros don't change anything, and reading `BSRR` would return 0 anyway.

---

## CMSIS: Names Instead of Numbers

Writing addresses by hand is slow and error-prone. ST provides a header file for each chip, `stm32f446xx.h`, in the **CMSIS** format defined by Arm. It describes every peripheral as a struct, with its registers in the right order:

```c
typedef struct
{
    volatile uint32_t MODER;    /* offset 0x00 */
    volatile uint32_t OTYPER;   /* offset 0x04 */
    volatile uint32_t OSPEEDR;  /* offset 0x08 */
    volatile uint32_t PUPDR;    /* offset 0x0C */
    volatile uint32_t IDR;      /* offset 0x10 */
    volatile uint32_t ODR;      /* offset 0x14 */
    volatile uint32_t BSRR;     /* offset 0x18 */
    /* ... */
} GPIO_TypeDef;

#define GPIOA  ((GPIO_TypeDef *)0x40020000U)
```

This is a simplified version of what is in the real file. Because the struct members are in the same order as the registers, `GPIOA->ODR` is exactly the address `0x40020000 + 0x14`. The same three steps now read:

```c
#include "stm32f4xx.h"

RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
GPIOA->MODER &= ~(3U << 10);
GPIOA->MODER |=  (1U << 10);
GPIOA->BSRR   =  (1U << 5);
```

The code does exactly the same as before, but the names match the reference manual.

---

## The HAL: Asking the Assistant

ST also provides the **HAL** (hardware abstraction layer), a library of functions that hide the registers:

```c
GPIO_InitTypeDef init = {0};

__HAL_RCC_GPIOA_CLK_ENABLE();

init.Pin   = GPIO_PIN_5;
init.Mode  = GPIO_MODE_OUTPUT_PP;
init.Pull  = GPIO_NOPULL;
init.Speed = GPIO_SPEED_FREQ_LOW;
HAL_GPIO_Init(GPIOA, &init);

HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);
```

| | Registers (CMSIS) | HAL |
|---|-------------------|-----|
| Code size and speed | Smallest and fastest | Larger and slower |
| Readability | Requires the reference manual | Reads almost like English |
| Moving to another STM32 | Often requires changes | Often works unchanged |
| Code generation | Written by hand | Generated by STM32CubeMX |
| What you learn | How the hardware really works | How to use the library |

Both are used in real products. This guide uses the HAL for setup, because CubeMX generates it, and registers wherever seeing them helps you understand the hardware. When something doesn't work, the registers are the truth: in the debugger you can read them and see what the HAL actually did.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| Writes to a peripheral have no effect | Its clock isn't enabled |
| Other pins of the port change too | `=` was used instead of `\|=`, `&=`, or `BSRR` |
| A loop that waits for a register bit never ends, or ends at once | `volatile` is missing, or the wrong bit is tested |
| `BSRR` always reads as 0 | It is write-only. Read `ODR` to see the output state |
| A pin set to output still doesn't drive the LED | The two-bit `MODER` field wasn't cleared first, so it holds another mode |
| Debugging stopped working after configuring port A | PA13 and PA14 are the debug pins. Their `MODER` bits were overwritten |

---

## Try It Yourself

1. Calculate the addresses of `GPIOC_IDR` and `GPIOB_ODR`.
2. The user button B1 is on PC13. Which register and which bit tell you whether it is pressed? Which RCC bit must be set first?
3. Write the two `BSRR` values that set PA5 high and PA6 low with a **single** write.
4. What is the value of `GPIOA_MODER` after the three steps of the LED program, starting from the reset value `0xA800 0000`?
5. Look up `GPIOx_IDR` in RM0390. What is its access type, and why does it make sense?

---

⬅️ [Previous: Clocks](clocks.md) | [⬆️ Microcontroller Basics](README.md)
