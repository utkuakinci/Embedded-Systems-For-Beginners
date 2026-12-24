# Common Errors

Most problems in embedded work are not new. A pin that does nothing, a UART that prints garbage, a sensor that never answers: thousands of people have met them before, and the cause is usually one of a handful. This lesson is a lookup table. Find your symptom, check the likely causes in order, and follow the link to the lesson that explains the details. It collects the "Common Mistakes" of the whole guide in one place, sorted by what you see rather than by topic.

## Topics Covered

- Build and linker errors
- Flashing and connection problems
- "Nothing happens": clock, pin, and power checks
- Communication problems
- RTOS problems

## In Simple Terms

This lesson is the **warning-light guide** in a car's manual: find the light that's on (the symptom), read what it means (the cause), and what to do about it (the fix).

**Example:** "my pin does nothing" is the "check fuel" light of the STM32: very often, the port's clock was never switched on.

---

## How to Use This Lesson

1. Find the section that fits: does it fail to **build**, to **flash**, to **do anything**, to **communicate**, or does it **crash**?
2. Go through the causes **from the top**. They are sorted roughly by how often they happen.
3. Check each one with a tool rather than by reading the code again: the debugger's SFR view, a multimeter, a logic analyzer.

```mermaid
flowchart TD
    S["Something is wrong"] --> B{"Does it build?"}
    B -- no --> BE["Build and linker errors"]
    B -- yes --> F{"Does it flash?"}
    F -- no --> FE["Flashing and connection"]
    F -- yes --> C{"Does it crash<br/>(HardFault, Default_Handler)?"}
    C -- yes --> HF["HardFaults lesson"]
    C -- no --> N{"Does anything happen?"}
    N -- no --> NE["Nothing happens"]
    N -- "yes, but wrong" --> CE["Communication, timing, RTOS"]
```

> 💡 Change **one thing at a time**, and write down what you tried. Changing three things at once and seeing it work leaves you not knowing which one fixed it, and maybe with two new bugs.

---

## Build and Linker Errors

Fix the **first** error first. Later errors are often only consequences of it ([The Build Process](../03-toolchain-and-setup/build-process.md)).

| Message or symptom | Likely cause |
|--------------------|--------------|
| `undefined reference to 'foo'` | `foo`'s `.c` file isn't in the build (`SRCS`, or excluded in CubeIDE), or the name is misspelled. With C++: a missing `extern "C"` ([Classes](../09-embedded-cpp/classes.md)) |
| `undefined reference to '__aeabi_uldivmod'`, `memcpy`, `memset` | The program needs a helper from libgcc or the C library: 64-bit division, a large struct copy, or an initialized local array. The examples link `-lgcc` ([Cost of C++](../09-embedded-cpp/cost-of-cpp.md)) |
| ``region `FLASH' overflowed`` or ``region `RAM' overflowed`` | The program or its variables don't fit. Look at the map file for the biggest items. In FreeRTOS, `configTOTAL_HEAP_SIZE` is often the culprit |
| `multiple definition of 'x'` | A variable is *defined* in a header that several `.c` files include. Put `extern` in the header and the definition in one `.c` file |
| `implicit declaration of function` | The header is missing. In C, the compiler then guesses the arguments, which can produce wrong code: treat it as an error |
| The program works with `-Og` but not with `-O2` | A missing `volatile` on a variable shared with an interrupt or with hardware ([Interrupts](../04-gpio-and-interrupts/interrupts.md)) |
| `fatal error: FreeRTOS.h: No such file or directory` | The submodule wasn't fetched: `git submodule update --init` ([FreeRTOS examples](../examples/freertos/README.md)) |

---

## Flashing and Connection Problems

| Symptom | Likely cause |
|---------|--------------|
| `No debug probe detected` | Another program uses the ST-LINK: close CubeIDE's debug session or a second CubeProgrammer ([Installation](../03-toolchain-and-setup/installation.md)) |
| No LED lights when plugged in, or the PC doesn't see the board | A charge-only USB cable, or the ST-LINK driver is missing |
| `No STM32 target found` | The CN2 jumpers are missing, or the program disabled the debug pins PA13/PA14 |
| The board can't be reached after a program ran | The program reconfigured PA13/PA14, or put the chip into Stop or Standby mode. Connect **under reset** ([Flashing](../03-toolchain-and-setup/flashing.md#what-to-try-when-flashing-fails)) |
| The old program still runs | The chip wasn't reset after flashing |
| A `.bin` was flashed but nothing runs | It went to the wrong address. A `.bin` has no address: use 0x0800 0000, or flash the `.elf` |
| The application behind a bootloader doesn't start | It was linked to 0x0800 0000 instead of its own start address, or the bootloader's validity check fails ([Bootloaders](../11-advanced/bootloader.md)) |

---

## "Nothing Happens": Clock, Pin, and Power Checks

The program builds, flashes, and doesn't crash, but the LED stays dark, the pin doesn't move, the peripheral does nothing. Check in this order:

**1. Is the program running at all?** Pause it in the debugger. Is it in `main()`'s loop, or stuck in a `while` waiting for a flag that never comes, or in `Default_Handler`?

**2. Is the peripheral's clock on?** Every peripheral starts with its clock off. Writes to its registers are then ignored, and reads usually return 0. In the debugger's SFR view, check the `RCC_AHB1ENR`, `RCC_APB1ENR`, or `RCC_APB2ENR` bit for **this** peripheral and **this** GPIO port. This is the most common cause of all ([GPIO Output](../04-gpio-and-interrupts/gpio-output.md)).

**3. Is the pin configured as you think?**

| Check | Register |
|-------|----------|
| Mode: input, output, alternate function, or analog | `GPIOx_MODER` |
| The right alternate function number, from the datasheet's table | `GPIOx_AFRL` / `GPIOx_AFRH` |
| Pull-up or pull-down where an input needs one | `GPIOx_PUPDR` |
| Push-pull or open-drain (I2C needs open-drain) | `GPIOx_OTYPER` |

**4. Is it the right pin?** Arduino names, morpho pins, and STM32 port names are three different things: D13 is PA5 on this board. Check UM1724, Table 19. Some pins are connected to something else on the board by solder bridges: PA2 and PA3 go to the ST-LINK, not to D1 and D0 ([UART](../07-communication/uart.md)).

**5. Is the hardware powered and connected?**

| Check | How |
|-------|-----|
| The module has power | Multimeter between its VCC and GND |
| Common ground | GND of every part connected together |
| 3.3 V versus 5 V | A 5 V module may not understand 3.3 V signals, and a 5 V signal on a pin that isn't 5 V tolerant can damage it |
| Loose wires on the breadboard | Wiggle them; measure continuity |

**6. Is the clock speed what the code assumes?** All examples assume 16 MHz HSI. A CubeMX project may run at 180 MHz, and then every hand-calculated baud rate, timer prescaler, and delay is wrong by the same factor.

---

## Communication Problems

### UART

| Symptom | Likely cause |
|---------|--------------|
| Garbage characters | Wrong baud rate on one side, or the clock isn't what the code assumes |
| Nothing at all | TX and RX not crossed, wrong COM port, the terminal is open on another program, or the alternate function isn't AF7 |
| The first characters after reset are missing | The terminal opened too late, or the program sent before the UART was ready |
| Bytes lost when receiving fast | Polling too slowly: use the RXNE interrupt with a ring buffer, or DMA ([UART](../07-communication/uart.md), [DMA](../11-advanced/dma.md)) |
| Received characters seem to wait until more arrive | Receiving with DMA without the IDLE line interrupt |

### I2C

| Symptom | Likely cause |
|---------|--------------|
| NACK after the address | Wrong address (7-bit vs 8-bit form), wiring, or the device has no power. Run the [I2C scan](../examples/07-i2c-scan/README.md) |
| The bus hangs, SDA or SCL stays low | Missing pull-ups, or a device was interrupted mid-transfer and still holds SDA |
| Works on the desk, fails with longer wires | Pull-ups too weak for the speed and the wire capacitance |
| The program waits forever for a flag | No timeout in the driver: always add one ([Writing a Driver](../08-sensors-and-actuators/writing-a-driver.md)) |

### SPI

| Symptom | Likely cause |
|---------|--------------|
| All bytes read 0xFF or 0x00 | MISO not connected, or the device isn't selected (CS) |
| Data shifted by one bit | Wrong CPOL/CPHA mode |
| Only the first transfer works | CS not toggled between transfers, or RXNE not read, causing an overrun ([SPI](../07-communication/spi.md)) |

### All buses

Record it with a [logic analyzer](logic-analyzer.md). It ends the argument between "I sent it" and "nothing arrived" in one minute.

---

## Timing and Interrupt Problems

| Symptom | Likely cause |
|---------|--------------|
| The interrupt handler never runs | Not enabled in the peripheral, in the NVIC, or both; or the handler's name doesn't match the vector table (it lands in `Default_Handler`) |
| The handler runs again and again | The interrupt flag isn't cleared in the handler |
| A variable changed in an interrupt never changes in `main()` | Missing `volatile` |
| Values are sometimes half-updated | A multi-byte variable shared with an interrupt without disabling it around the access ([Interrupts](../04-gpio-and-interrupts/interrupts.md)) |
| A button triggers several times | Contact bounce ([Debouncing](../04-gpio-and-interrupts/debouncing.md)) |
| The watchdog resets the board | The main loop or a task blocks longer than the timeout ([Watchdog](../05-timers-and-pwm/watchdog.md)) |
| `WFI` returns at once | A pending interrupt or flag ([Low-Power Modes](../11-advanced/low-power.md)) |

---

## RTOS Problems

| Symptom | Likely cause |
|---------|--------------|
| The program stops in `configASSERT` | Usually an interrupt with a priority more urgent than `configMAX_SYSCALL_INTERRUPT_PRIORITY` calling a FreeRTOS function ([Queues](../10-rtos/queues.md)) |
| A HardFault after a while, or in a task | Task stack too small: check the high-water marks and enable the stack overflow hook ([Tasks](../10-rtos/tasks.md)) |
| `xTaskCreate` fails | The FreeRTOS heap is full: `configTOTAL_HEAP_SIZE` too small |
| One task never runs | A task with higher priority never blocks (starvation) ([Tasks](../10-rtos/tasks.md)) |
| A task waits forever | `portMAX_DELAY` and nobody ever sends or gives |
| Mixed-up output from two tasks | A shared resource without a mutex ([Mutexes](../10-rtos/mutexes.md)) |
| Two tasks stop forever | Deadlock: they take two mutexes in different orders |
| Calling a FreeRTOS function from an interrupt crashes | Used the normal function instead of the `...FromISR` version |

---

## Crashes

The program stops in `HardFault_Handler` or `Default_Handler`, or LD2 blinks your crash pattern. Go to [HardFaults](hardfault.md): read the stacked PC, decode `CFSR`, and turn the address into a line with `addr2line`. The most frequent causes:

- An invalid pointer, or a buffer overflow that corrupted a pointer or a return address
- A stack overflow, especially in RTOS tasks
- A function pointer without the Thumb bit, or a NULL function pointer
- An FPU instruction with the FPU not enabled

---

## When Nothing Here Helps

- **Make it smaller.** Remove everything that isn't needed to show the problem. Often the bug appears while you remove things, and a small program is something others can help with.
- **Go back to something that worked.** Flash the matching example from this guide. If it works, compare its register settings with yours in the SFR view, one by one.
- **Read the errata.** Every STM32 has an **errata sheet** listing known silicon bugs and their workarounds. Search ST's website for "STM32F446 errata".
- **Explain it to someone**, or to a rubber duck. Saying each step out loud reveals the assumption that is wrong surprisingly often.

---

## Try It Yourself

1. Remove the GPIO clock enable from the [GPIO output example](../examples/04-gpio-output/README.md). In the debugger's SFR view, what do `GPIOA_MODER` and `GPIOA_ODR` show after the writes?
2. Change the baud rate in the [UART echo example](../examples/07-uart-echo/README.md) to 9600 but keep the terminal at 115 200. Record both sides with a logic analyzer.
3. Misspell `TIM2_IRQHandler` in the [timer interrupt example](../examples/05-timer-interrupt/README.md). Where does the program end up? Which CI check would have caught it?
4. Pick one table in this lesson and add a row from a problem you solved yourself.
5. Take your current project and draw its own version of the flowchart above: which checks would have found your last bug fastest?

---

⬅️ [Previous: Logic Analyzer](logic-analyzer.md) | [⬆️ Debugging & Troubleshooting](README.md)
