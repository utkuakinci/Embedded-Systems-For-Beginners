# C Basics for Embedded

C is the most common language for microcontrollers: it is small, fast, and gives you direct access to memory. This lesson is not a complete C course. It covers the parts you will meet in every firmware project, including a few that ordinary C tutorials often skip.

## Topics Covered

- Compiling and running the examples
- Variables and fixed-width types (`uint8_t`, `uint32_t`)
- Functions and control flow
- Pointers
- Structs
- `const`, `static`, and `volatile`

## In Simple Terms

A **variable** is a labeled jar, and its **type** is the size of the jar. A **function** is a recipe you can use again and again. A **pointer** is a note that says which shelf a jar is on. **`volatile`** is a warning on the label: "someone else may change what's inside, so look every time".

**Example:** a `uint8_t` jar holds values from 0 to 255. Put 256 in it and it wraps around to 0.

---

## Running the Examples

You don't need a board yet. Every example that contains a `main` function is a complete program for your computer. Choose one way to run it:

- **In the browser:** paste the code into an online C compiler such as [OnlineGDB](https://www.onlinegdb.com) (language: C).
- **On your computer:** if you have GCC, save the code as `main.c` and run:

```bash
$ gcc -Wall -Wextra main.c -o main
$ ./main
```

`-Wall -Wextra` turns on warnings. Keep them on: a warning costs you a minute, and the bug behind it can cost you an evening.

---

## How a Firmware Program Looks

A program on your computer does its job and ends. Firmware has nowhere to return to, so it runs forever. Almost every firmware `main` has this shape:

```c
int main(void)
{
    /* 1. Set up the hardware once */

    while (1)
    {
        /* 2. Do the work, again and again */
    }
}
```

The examples in this lesson print something and end, because they run on your computer.

---

## Variables and Fixed-Width Types

In C, the size of `int` depends on the machine: 32 bits on an STM32, but only 16 bits on many small 8-bit microcontrollers. In firmware you usually need to know the exact size, so use the types from `<stdint.h>`:

| Type | Size | Range |
|------|------|-------|
| `uint8_t` | 1 byte | 0 to 255 |
| `int8_t` | 1 byte | -128 to 127 |
| `uint16_t` | 2 bytes | 0 to 65 535 |
| `int16_t` | 2 bytes | -32 768 to 32 767 |
| `uint32_t` | 4 bytes | 0 to 4 294 967 295 |
| `int32_t` | 4 bytes | -2 147 483 648 to 2 147 483 647 |

The name tells you everything: `u` means unsigned (no negative values), and the number is the size in bits. For true/false values, use `bool` from `<stdbool.h>`.

### When the jar is full

```c
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    uint8_t counter = 254;

    for (int i = 0; i < 4; i++)
    {
        printf("%d\n", counter);
        counter++;
    }

    return 0;
}
```

```text
254
255
0
1
```

After 255, an 8-bit counter starts again at 0. There is no error message. Choose a type that is large enough for the biggest value you expect.

> ⚠️ Only **unsigned** types are guaranteed to wrap around like this. If a calculation with `int` overflows, the C standard doesn't define the result at all (**undefined behavior**).

### Named constants

Numbers without a name are hard to understand later. Give them one:

```c
#define LED_PIN         5U
#define BLINK_DELAY_MS  500U
```

The `U` makes the number unsigned. You will see it often in firmware, especially in [bitwise operations](bitwise-operations.md).

---

## Functions and Control Flow

A function has a return type, a name, and parameters. This one keeps a value inside a range:

```c
#include <stdint.h>
#include <stdio.h>

int32_t clamp(int32_t value, int32_t min, int32_t max)
{
    if (value < min)
    {
        return min;
    }
    else if (value > max)
    {
        return max;
    }
    return value;
}

int main(void)
{
    int32_t requests[] = {-20, 45, 130};

    for (int i = 0; i < 3; i++)
    {
        int32_t speed = clamp(requests[i], 0, 100);
        printf("requested %d, using %d\n", (int)requests[i], (int)speed);
    }

    return 0;
}
```

```text
requested -20, using 0
requested 45, using 45
requested 130, using 100
```

`requests` is an **array**: several values of the same type, one after another in memory. Counting starts at 0, so the three elements are `requests[0]`, `requests[1]`, and `requests[2]`.

> ⚠️ C doesn't check array limits. Writing to `requests[3]` may silently change some other variable. On a microcontroller, this is a classic cause of strange crashes.

### Choosing between several cases

`switch` is the usual way to write a **state machine**, a program that is always in exactly one of several states:

```c
typedef enum { LIGHT_RED, LIGHT_GREEN, LIGHT_YELLOW } LightState;

LightState next_state(LightState state)
{
    switch (state)
    {
        case LIGHT_RED:    return LIGHT_GREEN;
        case LIGHT_GREEN:  return LIGHT_YELLOW;
        case LIGHT_YELLOW: return LIGHT_RED;
        default:           return LIGHT_RED;   /* Something went wrong: be safe */
    }
}
```

An `enum` gives readable names to a list of numbers. You will use this pattern in the [Traffic Light project](../projects/01-traffic-light/README.md).

---

## Pointers

Every variable lives at an **address** in memory. A pointer is a variable that stores such an address.

| Code | Read it as |
|------|------------|
| `uint32_t *p;` | `p` is a pointer to a `uint32_t` |
| `p = &speed;` | Put the address of `speed` into `p` |
| `*p = 50;` | Go to that address and write 50 there |

```mermaid
flowchart LR
    P["p<br/>holds the address of speed"] -- "*p" --> S["speed<br/>holds 50"]
```

Why not use the variable directly? Because a function receives only **copies** of its arguments. With a pointer, it can change the original:

```c
#include <stdint.h>
#include <stdio.h>

void reset_copy(uint32_t value)
{
    value = 0;          /* Changes only the local copy */
}

void reset_original(uint32_t *value)
{
    *value = 0;         /* Follows the address and changes the original */
}

int main(void)
{
    uint32_t counter = 7;

    reset_copy(counter);
    printf("after reset_copy: %u\n", (unsigned)counter);

    reset_original(&counter);
    printf("after reset_original: %u\n", (unsigned)counter);

    return 0;
}
```

```text
after reset_copy: 7
after reset_original: 0
```

### Why pointers matter in firmware

On a microcontroller, the hardware itself is controlled through memory addresses. This line switches on pin PA5 of the STM32F446RE (and the board's green LED), provided that the pin has been set up as an output:

```c
*(volatile uint32_t *)0x40020014 |= (1U << 5);
```

Read it from the inside out: take the number `0x40020014`, treat it as the address of a `uint32_t`, go there, and turn on bit 5. Don't worry if it looks strange now. You will understand every part of it after [Registers](../02-microcontroller-basics/registers.md).

> ⚠️ Don't run this line on your computer. That address doesn't belong to your program, so the program will most likely crash.

---

## Structs

A struct groups values that belong together:

```c
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef struct
{
    uint8_t pin;
    bool is_on;
} Led;

void led_toggle(Led *led)
{
    led->is_on = !led->is_on;
}

int main(void)
{
    Led green = {.pin = 5, .is_on = false};

    led_toggle(&green);
    printf("LED on pin %d is %s\n", green.pin, green.is_on ? "on" : "off");

    led_toggle(&green);
    printf("LED on pin %d is %s\n", green.pin, green.is_on ? "on" : "off");

    return 0;
}
```

```text
LED on pin 5 is on
LED on pin 5 is off
```

- Use a **dot** when you have the struct itself: `green.pin`.
- Use an **arrow** when you have a pointer to it: `led->is_on`. This is short for `(*led).is_on`.

The STM32 libraries work the same way. In `GPIOA->ODR`, `GPIOA` is a pointer to a struct whose members are the registers of port A.

---

## `const`, `static`, and `volatile`

These three words appear everywhere in firmware.

### `const`: read-only

```c
const uint16_t sine_table[4] = {2048, 4095, 2048, 0};
```

The compiler reports an error if your code tries to change the table. On a microcontroller, there is a second benefit: global `const` data normally stays in flash and doesn't use up the much smaller RAM.

### `static`: keep it, or keep it private

Inside a function, a `static` variable keeps its value between calls:

```c
#include <stdint.h>
#include <stdio.h>

uint32_t count_press(void)
{
    static uint32_t presses = 0;   /* Set to 0 once, not on every call */
    presses++;
    return presses;
}

int main(void)
{
    count_press();
    count_press();
    printf("presses: %u\n", (unsigned)count_press());

    return 0;
}
```

```text
presses: 3
```

Outside a function, `static` has a different meaning: the variable or function is visible only inside its own `.c` file. Use it to hide the internal details of a driver.

### `volatile`: look every time

The compiler makes your code faster by leaving out work that seems unnecessary. Look at this loop:

```c
bool button_pressed = false;   /* Set to true by an interrupt */

while (!button_pressed)
{
    /* wait */
}
```

Nothing inside the loop changes `button_pressed`, so the compiler may read it once and then wait forever. It can't see that an interrupt changes the variable from outside. `volatile` forces a fresh read every time:

```c
volatile bool button_pressed = false;
```

Use `volatile` for:

- Hardware registers
- Variables shared between an interrupt and the rest of the program

> ⚠️ `volatile` doesn't make an operation uninterruptible. `counter++` on a `volatile` variable still consists of three steps (read, add, write), and an interrupt can arrive in between. The [Interrupts](../04-gpio-and-interrupts/interrupts.md) lesson deals with this.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| A value jumps from 255 to 0 | The type is too small. Use `uint16_t` or `uint32_t` |
| `if (x = 5)` is always true | `=` assigns and `==` compares |
| A function doesn't change your variable | It received a copy. Pass a pointer |
| `1 / 2` gives 0 | Dividing two integers drops the fraction. Use `1.0f / 2.0f` if you need it |
| A `switch` runs several cases | A `break` is missing |
| A loop waits forever, but only with optimization turned on | A shared variable is missing `volatile` |
| Crash after using a pointer | The pointer was never given a valid address |

---

## Try It Yourself

1. In the counter example, change `uint8_t` to `uint16_t`. What is printed now, and why?
2. Write a function `uint32_t average(const uint16_t *samples, uint32_t count)` that returns the average of an array. What should it do when `count` is 0?
3. Write a function `void swap(uint32_t *a, uint32_t *b)` that exchanges two values, and test it.
4. Put `next_state` into a complete program that prints the first six states of the traffic light.
5. Remove the word `static` from `count_press`. Predict the output before you run it.

---

⬅️ [Previous: Git Basics](git-basics.md) | [⬆️ Prerequisites](README.md) | [Next: Number Systems](number-systems.md) ➡️
