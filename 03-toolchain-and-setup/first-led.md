# Your First LED

Time to put everything together: create a project, build it, flash it, and watch the green LED blink. You will do it three times, with less help each time. First with CubeMX and the HAL, then with registers inside the same project, and finally with a bare-metal project where you have written every line yourself.

## Topics Covered

- Creating a project for the Nucleo-F446RE
- The structure of a generated project
- Blinking the on-board LED (PA5)
- The same blink with registers
- A bare-metal project without generated code

## In Simple Terms

Blinking an LED is the **"testing, one, two" into a microphone**. The message itself isn't interesting. Hearing it proves that the whole chain works: the microphone, the cable, the amplifier, and the speaker.

**Example:** when the green LED blinks, you know the compiler, the ST-LINK, the clock setup, and the pin configuration all work.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | The LED **LD2** is already on the board, connected to **PA5** |
| USB Mini-B data cable | Into **CN1** |

No wiring is needed. LD2 is on when PA5 is high (UM1724, section 7.6).

---

## Part 1: A CubeMX Project with the HAL

### Create the project in CubeMX

1. Start **STM32CubeMX** and choose **Access to Board Selector**.
2. In *Commercial Part Number*, type `NUCLEO-F446RE`, select the board in the list, and click **Start Project**.
3. CubeMX asks whether to **initialize all peripherals with their default mode**. Click **Yes**. It then sets up the board's LED, button, and the USART2 connection to the ST-LINK for you.
4. Look at the chip in the *Pinout* view: **PA5** is green and labelled `LD2 [Green Led]`, in mode `GPIO_Output`. **PC13** is labelled `B1 [Blue PushButton]`.
5. Open the **Clock Configuration** tab and look at the clock tree from [Clocks](../02-microcontroller-basics/clocks.md). Leave it as it is.
6. Open the **Project Manager** tab:
   - *Project Name*: `first-led`
   - *Project Location*: your workspace folder, for example `C:\stm32\workspace`
   - *Toolchain / IDE*: **STM32CubeIDE**
7. Click **GENERATE CODE**, then **Close**.

### Import it into CubeIDE

1. In **STM32CubeIDE**, choose *File → STM32 Project Create/Import*.
2. Under *Import STM32 Project*, choose **STM32CubeMX/STM32CubeIDE Project**, then **Next**.
3. Select the `first-led` folder, then **Finish**.

The project appears in the *Project Explorer* on the left.

> 💡 Later, when you change the configuration in CubeMX, click **GENERATE CODE** again, and then press **F5** in CubeIDE to refresh the file list.

### The structure of the generated project

```text
first-led/
├── first-led.ioc                 ← the CubeMX configuration. Open it in CubeMX, not CubeIDE
├── Core/
│   ├── Inc/
│   │   └── main.h                ← pin names such as LD2_Pin
│   ├── Src/
│   │   ├── main.c                ← your code goes here
│   │   ├── stm32f4xx_it.c        ← interrupt handlers
│   │   └── system_stm32f4xx.c    ← SystemInit(): FPU and vector table setup
│   └── Startup/
│       └── startup_stm32f446retx.s   ← vector table and Reset_Handler
├── Drivers/
│   ├── CMSIS/                    ← stm32f446xx.h: register names
│   └── STM32F4xx_HAL_Driver/     ← the HAL library
└── STM32F446RETX_FLASH.ld        ← the linker script
```

You know almost every part already: the [startup code and linker script](startup-and-linker-script.md), the [CMSIS names and the HAL](../02-microcontroller-basics/registers.md#cmsis-names-instead-of-numbers).

### What `main()` does

Open `Core/Src/main.c`. Without the comments, `main()` looks like this:

```c
int main(void)
{
    HAL_Init();               /* Set up the HAL and the 1 ms SysTick timer */
    SystemClock_Config();     /* Set up the clock tree from the Clock Configuration tab */
    MX_GPIO_Init();           /* Enable the GPIO clocks, make PA5 an output, ... */
    MX_USART2_UART_Init();    /* Set up USART2 for the virtual COM port */

    while (1)
    {
    }
}
```

The functions that start with `MX_` are generated from your CubeMX settings. Look inside `MX_GPIO_Init()`: you will find `__HAL_RCC_GPIOA_CLK_ENABLE()` and the `HAL_GPIO_Init()` call from the [Registers](../02-microcontroller-basics/registers.md#the-hal-asking-the-assistant) lesson.

### USER CODE: where to write

The generated file is full of pairs of comments like these:

```c
/* USER CODE BEGIN 3 */
/* USER CODE END 3 */
```

> ⚠️ **Write your code only between `USER CODE BEGIN` and `USER CODE END`.** When you generate the code again, CubeMX rewrites the whole file and keeps only what is between these markers. Everything else is lost without a warning.

### Make it blink

Find the main loop in `main.c` and add two lines between `USER CODE BEGIN 3` and `USER CODE END 3`:

```c
  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
    HAL_Delay(500);
  }
  /* USER CODE END 3 */
```

| Line | Meaning |
|------|---------|
| `HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin)` | If PA5 is low, set it high, and the other way round. `LD2_GPIO_Port` and `LD2_Pin` are defined in `main.h` from the label in CubeMX: they mean `GPIOA` and `GPIO_PIN_5` |
| `HAL_Delay(500)` | Wait 500 ms. It counts the 1 ms ticks of the SysTick timer that `HAL_Init()` started |

### Build and run

1. Click 🔨 **Build**. The *Console* ends with the `size` output and `Build Finished. 0 errors`.
2. Click ▶️ **Run**. The first time, accept the default launch configuration.
3. The *Console* reports that the download was verified, and the green LED blinks: 500 ms on, 500 ms off.

🎉 That is your first embedded program. Unplug the board and plug it in again: it still blinks, because the program is in flash.

Now change `500` to `100`, and run again. Then try `HAL_Delay(50)` followed by a second toggle and `HAL_Delay(950)`: a short flash once per second.

---

## Part 2: The Same Blink with Registers

Inside the same project, you can replace the HAL calls with register accesses. `main.h` includes the HAL, which brings in the CMSIS names from `stm32f446xx.h`:

```c
    /* USER CODE BEGIN 3 */
    GPIOA->ODR ^= (1U << 5);    /* toggle PA5 */
    HAL_Delay(500);
  }
  /* USER CODE END 3 */
```

`^=` flips the bit with XOR ([Bitwise Operations](../00-prerequisites/bitwise-operations.md)). The clock and the output mode are still set up by `MX_GPIO_Init()`, so one line is enough. The LED blinks exactly as before.

Use the debugger to watch it happen:

1. Click 🐞 **Debug**. The program stops at the first line of `main()`.
2. Open *Window → Show View → SFRs* (special function registers), and expand **GPIOA → ODR**.
3. Set a breakpoint on the `GPIOA->ODR` line (double-click in the left margin), and click **Resume** (F8) several times.

Bit `ODR5` changes on every stop, and the LED follows it. The register from the reference manual, the line of C code, and the light on the board are the same thing.

---

## Part 3: Bare Metal, Without Generated Code

Finally, the whole program without CubeMX, without the HAL, and without any file from ST. The [bare-metal example](../examples/03-blink-bare-metal/README.md) contains four small files:

| File | Contents | Lesson |
|------|----------|--------|
| `main.c` | The three steps from [Registers](../02-microcontroller-basics/registers.md#switching-on-the-led-with-three-registers), plus a loop that toggles PA5 | Registers |
| `startup.c` | Vector table and `Reset_Handler` | [Startup Code & Linker Script](startup-and-linker-script.md) |
| `linker.ld` | Flash and RAM layout | [Startup Code & Linker Script](startup-and-linker-script.md#the-linker-script) |
| `Makefile` | The compiler flags and the build steps | [The Build Process](build-process.md) |

Here is `main.c`:

```c
#include <stdint.h>

#define RCC_AHB1ENR  (*(volatile uint32_t *)0x40023830U)  /* RCC base 0x40023800 + 0x30 */
#define GPIOA_MODER  (*(volatile uint32_t *)0x40020000U)  /* GPIOA base 0x40020000 + 0x00 */
#define GPIOA_ODR    (*(volatile uint32_t *)0x40020014U)  /* GPIOA base + 0x14 */

#define LED_PIN      5U

static void delay(volatile uint32_t count)
{
    /* volatile: the compiler must not remove this "useless" loop */
    while (count > 0U)
    {
        count--;
    }
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0);                 /* GPIOAEN: switch on the clock of port A */

    GPIOA_MODER &= ~(3U << (LED_PIN * 2U));   /* clear the two mode bits of PA5 */
    GPIOA_MODER |=  (1U << (LED_PIN * 2U));   /* 01 = general-purpose output */

    while (1)
    {
        GPIOA_ODR ^= (1U << LED_PIN);         /* toggle PA5 */
        delay(500000U);
    }
}
```

There is no clock setup: after reset, the chip runs from the 16 MHz HSI oscillator, which is enough. There is no `HAL_Delay()` either, because nothing starts the SysTick timer. The delay is a loop that counts down, so its length depends on the compiler and the optimization level. You will replace it with a real timer in [Timers](../05-timers-and-pwm/timers.md).

Build and flash it from a terminal in the example folder ([command-line tools](installation.md#optional-the-command-line-tools)):

```bash
make
make flash
```

```text
   text    data     bss     dec     hex filename
    220       0       0     220      dc build/blink.elf
```

220 bytes of flash. The HAL project of Part 1 needs several kilobytes for the same result, because it also sets up the clock tree, SysTick, USART2, and the HAL's own error handling.

> ✅ This example is built automatically by GitHub Actions whenever it changes, so it is known to compile and link. Tell us in an issue if it doesn't run on your board.

### Three ways, compared

| | Part 1: HAL | Part 2: registers + HAL setup | Part 3: bare metal |
|---|-------------|-------------------------------|--------------------|
| Who sets up the clock and pins | CubeMX-generated code | CubeMX-generated code | You |
| Delay | `HAL_Delay()`, accurate to 1 ms | `HAL_Delay()` | Counting loop, not accurate |
| Flash used | Several KB | Several KB | 220 bytes |
| What you learn | The normal workflow | How the HAL maps to registers | What really happens from reset to `main()` |

The rest of this guide uses **Part 1's workflow**: CubeMX for the setup, then your own code between the `USER CODE` markers, with registers wherever they make the hardware clearer.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| My code disappeared after generating again | It was outside the `USER CODE BEGIN` / `END` markers |
| `LD2_Pin undeclared` | The board was created with *Access to MCU Selector* instead of the board selector, or the label of PA5 was changed. Use `GPIO_PIN_5` and `GPIOA`, or set the label `LD2` in CubeMX |
| The LED looks constantly on, a little dimmer than usual | `HAL_Delay()` is missing, so it toggles far too fast to see |
| The LED doesn't change at all | The toggle isn't inside the `while` loop, or the code is outside the `USER CODE` markers and was overwritten |
| CubeIDE doesn't show the files from CubeMX | Press F5 to refresh the project |
| The bare-metal LED blinks much faster or slower than expected | Normal: a counting loop depends on the optimization level |
| `Build Finished` with errors in a file you didn't touch | Read the first error. Often a typo in your lines in `main.c` breaks the lines after it |

---

## Try It Yourself

1. Make the LED blink an SOS signal: three short flashes, three long flashes, three short flashes, and a pause.
2. Read the button: while B1 (PC13) is pressed, blink fast, otherwise slowly. Use `HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin)`. Remember that B1 reads **low** when pressed.
3. In Part 2, replace the `ODR` line with two `BSRR` writes, one to switch the LED on and one to switch it off.
4. In the bare-metal example, change the delay count until the LED blinks once per second. Measure ten blinks with a stopwatch. Then change `-Og` to `-O2` in the Makefile: what happens to the speed?
5. Compare the `text` size of Part 1 in the *Debug* and *Release* configurations.

---

⬅️ [Previous: Flashing the Board](flashing.md) | [⬆️ Toolchain & Setup](README.md)
