# Classes for Hardware

The examples so far are written in C. C++ runs on the same microcontroller, with the same compiler family, and can make firmware easier to read: a class keeps a piece of hardware and the functions that control it together. This lesson turns the familiar LED and button code into classes, shows how global objects get set up before `main()`, and explains how C and C++ code work together.

## Topics Covered

- From C structs and functions to classes
- Constructors
- Encapsulation with `private`
- Mixing C and C++ (`extern "C"`)

## In Simple Terms

A **class** is a cookie cutter, and an **object** is a cookie made with it. Design the shape "LED" once, then make as many LEDs as you need, each with its own pin. **`private`** is the sealed case of a device: you use the buttons outside and don't touch the wires inside.

**Example:** `green` and `red` are two `Led` objects from the same cutter. Calling `green.on()` doesn't affect the red one.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | LD2 and B1 on the board |
| LED and 330 Ω resistor (optional) | On D12 (PA6), as in [GPIO Output](../04-gpio-and-interrupts/gpio-output.md#wiring) |

## Wiring

| From | To |
|------|----|
| D12 (PA6, CN5) | 330 Ω resistor → LED anode (long leg) |
| LED cathode (short leg) | GND |

---

## From C to C++

In C, you would describe an LED with a struct and a set of functions that take it as their first argument:

```c
typedef struct
{
    uint32_t pin;
} led_t;

void led_init(led_t *led, uint32_t pin);
void led_on(led_t *led);
void led_off(led_t *led);

led_t green;
led_init(&green, 5U);
led_on(&green);
```

This works, and many C drivers look like this. But nothing stops anyone from changing `green.pin` directly, or from forgetting `led_init` before `led_on`.

A C++ **class** puts the data and the functions into one unit:

```cpp
class Led
{
public:
    Led(GpioPort& port, uint32_t pin);   // constructor: runs when an object is made
    void on();
    void off();
    void toggle();
    bool isOn() const;

private:
    GpioPort& port_;
    uint32_t  pin_;
};

Led green(portA(), 5U);                  // made and set up in one step
green.on();
```

| C | C++ |
|---|-----|
| `led_on(&green)` | `green.on()` |
| The struct is passed explicitly | The object is passed automatically, as the hidden pointer `this` |
| `led_init()` must not be forgotten | The constructor runs automatically |
| Anyone can change `green.pin` | `pin_` is `private`: only the class's own functions can touch it |

The machine code is almost the same: a member function is a normal function with one extra, hidden argument. You pay nothing for the nicer syntax.

---

## Describing Registers with a Struct

The GPIO registers of a port lie one after another in memory, 4 bytes apart (RM0390, section 7.4.11). A struct with the same layout describes them:

```cpp
struct GpioPort
{
    volatile uint32_t MODER;     // 0x00
    volatile uint32_t OTYPER;    // 0x04
    volatile uint32_t OSPEEDR;   // 0x08
    volatile uint32_t PUPDR;     // 0x0C
    volatile uint32_t IDR;       // 0x10
    volatile uint32_t ODR;       // 0x14
    volatile uint32_t BSRR;      // 0x18
    volatile uint32_t LCKR;      // 0x1C
    volatile uint32_t AFRL;      // 0x20
    volatile uint32_t AFRH;      // 0x24
};

inline GpioPort& portA() { return *reinterpret_cast<GpioPort*>(0x40020000U); }
```

`portA().BSRR` is now the register at `0x40020018`. Instead of a list of address macros per port, there is one struct and one base address per port. ST's own CMSIS headers describe every peripheral this way, in C (`GPIOA->BSRR`).

---

## Constructors

A **constructor** has the class's name and no return type. It runs whenever an object is created, so it is the natural place for setup:

```cpp
Led(GpioPort& port, uint32_t pin)
    : port_(port), pin_(pin)            // member initializer list: fills the members first
{
    enableClock(port_);                  // RCC_AHB1ENR: the port's clock
    port_.MODER &= ~(3U << (pin_ * 2U));
    port_.MODER |=  (1U << (pin_ * 2U)); // output
    off();
}
```

The part after the colon is the **member initializer list**. It sets the members before the body runs. A reference like `port_` must be set there: a reference can't be changed later.

### Global objects: set up before `main()`

The [LED class example](../examples/09-led-class/README.md) creates its objects outside of any function:

```cpp
Led    green(portA(), 5U);
Led    external(portA(), 6U);
Button userButton(portC(), 13U, true);

int main()
{
    /* the pins are already set up here */
}
```

Who calls their constructors? The compiler collects them into one function per source file and puts its address into a table, the section `.init_array`. The shared [startup code](../examples/common/startup.c) walks through that table before it calls `main()`:

```c
for (init_function_t *f = __init_array_start; f < __init_array_end; f++)
{
    (*f)();
}
main();
```

In the example, `.init_array` is 4 bytes: a single function pointer, for all three objects of `main.cpp` (measured by GitHub Actions). A C program has an empty table, and the loop does nothing.

> ⚠️ Global constructors run in an order you can't fully control: within one file from top to bottom, but between files in any order. Don't let one global object's constructor use another file's global object. And keep constructors short: they run before `main()`, before anything else is set up.

---

## Encapsulation with `private`

Members under `private:` can only be used by the class's own functions. Members under `public:` are the interface for everyone else:

```cpp
Led green(portA(), 5U);

green.on();          // fine: public
green.pin_ = 7U;     // compiler error: 'uint32_t Led::pin_' is private
```

This is the same idea as `static` in a C driver ([Writing a Driver](../08-sensors-and-actuators/writing-a-driver.md#header-and-source-files)), but per object instead of per file. The trailing underscore in `pin_` is just a common naming habit for members.

### `const` member functions

A `const` after a member function promises that it doesn't change the object:

```cpp
bool isOn() const { return (port_.ODR & (1U << pin_)) != 0U; }
```

It can be called on a `const Led&`. The compiler checks the promise.

---

## Mixing C and C++

Real projects mix both languages: the HAL and CubeMX's generated code are C, your new code may be C++. The linker joins them, but only if the **names** match.

### Name mangling

C++ allows several functions with the same name and different arguments (**overloading**). To tell them apart, the compiler adds the argument types to the name in the object file. This is called **name mangling**:

| Source | Name in the object file |
|--------|-------------------------|
| C: `void systick_init(void)` | `systick_init` |
| C++: `void systick_init()` | `_Z12systick_initv` |
| C++: `void Led::on()` | `_ZN3Led2onEv` |

If C++ code calls `systick_init`, it looks for `_Z12systick_initv`, but the C file only provides `systick_init`. The linker reports an "undefined reference".

### `extern "C"`

`extern "C"` tells the C++ compiler to use the plain C name. A header that both languages include wraps its declarations like this:

```c
#ifdef __cplusplus
extern "C" {
#endif

void     systick_init(void);
uint32_t systick_ms(void);

#ifdef __cplusplus
}
#endif
```

A C compiler doesn't define `__cplusplus`, so it never sees the `extern "C"` lines. ST's HAL headers are written exactly this way, which is why C++ code can call `HAL_GPIO_WritePin` directly.

### Interrupt handlers in C++

The vector table in `startup.c` is C code and refers to handlers by their C names. A handler written in C++ needs `extern "C"`:

```cpp
extern "C" void SysTick_Handler()
{
    milliseconds = milliseconds + 1U;
}
```

> ⚠️ Without `extern "C"`, the function compiles and links without any error, but under the name `_Z15SysTick_Handlerv`. The vector table still points to the weak `Default_Handler`, and the first SysTick interrupt stops the program in its endless loop. The examples' CI checks that the vector table really points to the C++ handlers.

---

## How the Examples Compile C++

`.cpp` files in an example's `SRCS` are compiled with `arm-none-eabi-g++` ([common.mk](../examples/common/common.mk)). A few options switch off C++ features that cost a lot on a microcontroller:

| Option | Switches off |
|--------|--------------|
| `-fno-exceptions` | `throw` and `try` / `catch` |
| `-fno-rtti` | `dynamic_cast` and `typeid` |
| `-fno-threadsafe-statics` | Locking around the first use of a `static` local object |
| `-fno-use-cxa-atexit` | Uses `atexit()` instead of `__cxa_atexit()` to register destructors of global objects. Neither exists without the C library, so the examples avoid global objects with destructors: `main()` never returns anyway |

The programs are also linked without the C++ standard library. [What C++ Costs](cost-of-cpp.md) explains each of these.

### C++ in a CubeIDE project

CubeMX generates `main.c` in C. To use C++ in a CubeIDE project:

1. Right-click the project and choose **Convert to C++**.
2. Put your code into a C++ file, for example `app.cpp`, with one entry function declared `extern "C"`:

   ```cpp
   extern "C" void app_main()
   {
       static Led green(portA(), 5U);
       while (true)
       {
           green.toggle();
           HAL_Delay(250);
       }
   }
   ```

3. Call `app_main()` from `main.c`, between `/* USER CODE BEGIN 2 */` and `/* USER CODE END 2 */`.

CubeMX can regenerate `main.c` at any time without touching your C++ code.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| `undefined reference to 'systick_init()'`, with parentheses | The C header has no `extern "C"`: C++ looks for the mangled name |
| The program ends up in `Default_Handler` at the first interrupt | The handler in a `.cpp` file isn't `extern "C"` |
| A global object doesn't work, although its code is right | The startup code doesn't call the `.init_array` constructors, or the object's constructor uses another global object that isn't ready yet |
| `error: '... ' is private within this context` | Code outside the class touches a `private` member: add a public function |
| `error: passing 'const Led' as 'this' argument discards qualifiers` | A function that doesn't change the object isn't marked `const` |

---

## Try It Yourself

1. Run the [LED class example](../examples/09-led-class/README.md). Add a third `Led` on another pin, without changing the class.
2. Give `Led` a function `blink(uint32_t times)`. Why does it need `systick_delay_ms`, and what does that mean for the class's independence from the rest of the program?
3. Remove `extern "C"` from `systick.h` and build. Read the linker error, and find the mangled name in it.
4. Add `Button::wasPressed()`, which returns `true` only once per press: on the change from released to pressed. Which new member does the class need to remember?
5. Rewrite `Led` from the [GPIO Output](../04-gpio-and-interrupts/gpio-output.md) lesson's C code as a C struct with functions, and compare both builds' sizes in the map files.

---

[⬆️ Embedded C++](README.md) | [Next: RAII](raii.md) ➡️
