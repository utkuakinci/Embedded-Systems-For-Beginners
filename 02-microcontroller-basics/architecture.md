# Inside the STM32F446RE

A microcontroller is more than a processor. Most of the chip's area is taken up by memory and by **peripherals**: small hardware blocks that count time, send serial data, or measure voltages on their own. This lesson gives you a map of the chip, so that you know where each part sits and how the processor reaches it.

## Topics Covered

- The Arm Cortex-M4 core and its FPU
- Peripherals
- Buses (AHB and APB)
- The memory map

## In Simple Terms

Look inside the food truck. The **CPU** is the cook who follows the recipe step by step. The **peripherals** are kitchen machines, such as the timer and the mixer, that keep running by themselves once switched on. The **buses** are the aisles along which everything is carried.

**Example:** the cook sets a timer peripheral once. The timer then counts by itself while the cook does something else.

---

## The Big Picture

```mermaid
flowchart TB
    CPU["Cortex-M4 core + FPU"] <--> BM{{"Bus matrix"}}
    DMA["DMA controllers"] <--> BM
    BM <--> FL["Flash<br/>512 KB"]
    BM <--> RAM["SRAM<br/>128 KB"]
    BM <--> AHB1["AHB1: up to 180 MHz<br/>GPIO A–H, RCC, DMA"]
    AHB1 <--> APB2["APB2: up to 90 MHz<br/>TIM1, USART1, SPI1, ADC1–3"]
    AHB1 <--> APB1["APB1: up to 45 MHz<br/>TIM2–7, USART2, I2C1–3, CAN"]
```

The diagram is simplified: the chip has more buses and many more peripherals. The important idea is that everything is connected through a **bus matrix**, and each peripheral sits on one particular bus.

---

## The Cortex-M4 Core

The processor at the center was designed by **Arm**. ST builds it into its chip, just as many other manufacturers build the same core into theirs. That is why tools and knowledge carry over between microcontrollers from different companies.

| Feature | What it means for you |
|---------|-----------------------|
| **32-bit** | It works with 32-bit numbers in one step. Registers and addresses are 32 bits wide |
| **Up to 180 MHz** | Up to 180 million clock cycles per second. Most simple instructions take one cycle |
| **FPU** | A floating-point unit: `float` calculations are done in hardware and are fast. `double` is still calculated in software and is much slower |
| **DSP instructions** | Special instructions that speed up signal processing, such as filters |
| **NVIC** | The interrupt controller. It decides which interrupt runs first ([Interrupts](../04-gpio-and-interrupts/interrupts.md)) |
| **SysTick** | A small timer inside the core, often used for a 1 ms "tick" |

> 💡 Use `float`, not `double`, for calculations on this chip, and write constants as `3.14f` instead of `3.14`. Without the `f`, the compiler uses `double`.

---

## Peripherals: the Kitchen Machines

The CPU could, in theory, do everything in software: count time in a loop, or switch a pin on and off for every bit of a serial message. That would keep it busy all the time. **Peripherals** do this work in hardware, in parallel with the CPU.

| Peripheral | Job | Lesson |
|------------|-----|--------|
| GPIO | Read and set pins | [GPIO Output](../04-gpio-and-interrupts/gpio-output.md) |
| Timers (TIM) | Measure time, create PWM signals | [Timers](../05-timers-and-pwm/timers.md) |
| ADC / DAC | Convert between voltages and numbers | [ADC](../06-analog/adc.md) |
| USART / UART | Serial communication | [UART](../07-communication/uart.md) |
| I2C, SPI, CAN | Communication with chips and devices | [Module 07](../07-communication/README.md) |
| DMA | Moves data without the CPU | [DMA](../11-advanced/dma.md) |
| RCC | Reset and clock control: switches the clock of every other peripheral on and off | [Clocks](clocks.md) |

According to its datasheet, the STM32F446RE has seventeen timers, three ADCs, and twenty communication interfaces. You will only need a few of them.

Peripherals of the same kind are numbered: `USART1`, `USART2`, `USART3`, and so on. They work the same way but are connected to different pins and buses.

---

## Buses: the Aisles

A **bus** is the set of connections over which the CPU reads and writes memory and peripherals. The STM32F446RE has several, with different speeds:

| Bus | Maximum clock | Typical members |
|-----|---------------|-----------------|
| **AHB1** | 180 MHz | GPIO ports, RCC, DMA |
| **APB2** | 90 MHz | TIM1, USART1, SPI1, ADCs |
| **APB1** | 45 MHz | TIM2 to TIM7, USART2, I2C, CAN |

Why not run everything at full speed? Fast buses use more energy, and many peripherals don't need the speed. A UART that sends 11 520 bytes per second is in no hurry.

Two things about buses will matter to you later:

- **Every peripheral's clock is switched on through its bus.** The GPIO ports sit on AHB1, so you enable them in the register `RCC_AHB1ENR`. USART2 sits on APB1, so you enable it in `RCC_APB1ENR`.
- **A peripheral's speed depends on its bus clock.** A UART on APB2 can reach higher baud rates than the same UART on APB1.

The datasheet's block diagram shows which bus each peripheral is connected to.

---

## The Memory Map

The Cortex-M4 has a 32-bit address space: 4 GB of possible addresses, from `0x00000000` to `0xFFFFFFFF`. The chip has far less memory than that, so most addresses are unused. The rest is divided into regions:

| Address | Contents |
|---------|----------|
| `0x0000 0000` | A mirror of the memory the chip starts from, usually flash |
| `0x0800 0000` | **Flash**: your program (512 KB) |
| `0x1FFF 0000` | System memory: ST's built-in bootloader ([Bootloaders](../11-advanced/bootloader.md)) |
| `0x2000 0000` | **SRAM**: your variables (128 KB) |
| `0x4000 0000` | **Peripherals** |
| `0xE000 0000` | Peripherals inside the Cortex-M4 core, such as the NVIC and SysTick |

The peripheral region is split further. Each peripheral gets its own small block of addresses. Some examples from the datasheet's memory map (DS10693, Table 12):

| Address | Peripheral |
|---------|------------|
| `0x4002 0000` | GPIOA |
| `0x4002 0400` | GPIOB |
| `0x4002 0800` | GPIOC |
| `0x4002 3800` | RCC |

**Peripherals look like memory to the CPU.** To switch on the LED, the CPU writes a number to an address in the GPIOA block, just as it would write a variable. This idea is called **memory-mapped I/O**, and it is the subject of the [Registers](registers.md) lesson.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| Floating-point maths is unexpectedly slow | `double` was used instead of `float`, or the FPU isn't enabled in the project settings |
| A peripheral is configured but does nothing | Its clock isn't switched on in the RCC |
| A UART can't reach the desired baud rate | Its bus clock is too low |
| A pin can't be used for the peripheral you want | That peripheral isn't available on that pin. Check the alternate function table ([Reading Datasheets](../01-electronics-basics/reading-datasheets.md#pinouts-and-alternate-functions)) |

---

## Try It Yourself

1. In which address region is a variable at `0x20001234`? And an instruction at `0x080004A0`?
2. GPIOD comes after GPIOC in the memory map. Using the pattern in the table above, guess its start address. Check your guess in DS10693, Table 12.
3. Find the block diagram in the datasheet. Which bus is SPI2 connected to? And USART6?
4. Why is the clock speed of a microcontroller not the only thing that decides how fast your program runs? Think of the flash memory and the buses.
5. Explain in your own words why peripherals make a microcontroller more powerful, even though they don't make the CPU faster.

---

⬅️ [Previous: What Is a Microcontroller?](what-is-a-microcontroller.md) | [⬆️ Microcontroller Basics](README.md) | [Next: Memory: Flash & RAM](memory.md) ➡️
