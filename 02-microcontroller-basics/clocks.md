# Clocks

Everything in a microcontroller happens in step with a clock signal: the CPU executes instructions, timers count, and serial ports send bits. This lesson explains where the clock comes from, how it is made faster or slower for different parts of the chip, and why a peripheral without a clock does nothing at all.

## Topics Covered

- What a clock signal is
- Internal and external clock sources
- The PLL
- The clock tree and bus prescalers
- Enabling a peripheral's clock

## In Simple Terms

The clock is the **drummer on a rowing boat**: everyone moves on the beat. A faster beat gets more done but uses more energy. Different teams can row to every second or fourth beat (**prescalers**). A peripheral whose clock is switched off can't hear the drum, so it doesn't move at all.

**Example:** you configure a GPIO pin correctly and nothing happens, because you forgot to turn on that port's clock in the RCC.

---

## What a Clock Is

A clock is a square wave that switches between low and high at a fixed rate:

```text
      ___     ___     ___     ___
_____|   |___|   |___|   |___|   |___
     |<----->|
      1 period
```

| Value | Meaning | At 16 MHz | At 180 MHz |
|-------|---------|-----------|------------|
| Frequency | Periods per second | 16 000 000 | 180 000 000 |
| Period | Time of one period | 62.5 ns | about 5.6 ns |

A higher frequency means more work per second, but also more current. The chip's current consumption rises roughly in proportion to its clock frequency. A battery-powered device therefore often runs at a lower speed than the maximum.

---

## Clock Sources

The STM32F446RE can use four clock sources (RM0390 Rev 9, section 6.2):

| Source | Frequency | Where | Accuracy | Used for |
|--------|-----------|-------|----------|----------|
| **HSI** | 16 MHz | Inside the chip (RC oscillator) | About 1 % | The default after reset |
| **HSE** | 4 to 26 MHz | Outside: crystal or clock signal | Much better | Exact timing, USB, CAN |
| **LSI** | About 32 kHz | Inside the chip | Low | Watchdog |
| **LSE** | 32.768 kHz | Outside: watch crystal | High | Real-time clock |

The names are easy to remember: **H**igh or **L**ow **S**peed, **I**nternal or **E**xternal.

**After every reset, the chip runs from the HSI at 16 MHz.** Your program then decides whether to switch to something faster or more accurate.

### Is 1 % accurate enough?

For blinking an LED, yes. For a UART, usually yes. For a clock that must stay correct for months, no: 1 % is about 15 minutes a day. For USB, the HSI isn't accurate enough at all.

### The external clock on your Nucleo board

The board has no HSE crystal fitted by default. Depending on its hardware version, it gets its external clock from somewhere else (UM1724 Rev 17, section 7.9.1):

| Sticker on the bottom | HSE |
|-----------------------|-----|
| MB1136 **C-01** | Not used |
| MB1136 **C-02** or higher | 8 MHz from the ST-LINK chip |

The examples in this guide use the HSI, so they work on every version.

---

## The PLL: Making the Beat Faster

16 MHz is far below the chip's maximum of 180 MHz. A **PLL** (phase-locked loop) produces a higher frequency from a lower one. You configure it with a few factors:

```mermaid
flowchart LR
    IN["HSI<br/>16 MHz"] --> M["÷ M"] --> N["× N"] --> P["÷ P"] --> OUT["SYSCLK"]
```

One way to reach 180 MHz from the HSI:

```text
16 MHz  ÷ 8 (M)   =   2 MHz    must be between 1 and 2 MHz
 2 MHz  × 180 (N) = 360 MHz    must be between 100 and 432 MHz
360 MHz ÷ 2 (P)   = 180 MHz    P can be 2, 4, 6, or 8
```

The limits come from the description of the register `RCC_PLLCFGR` in the reference manual. Outside them, the PLL doesn't work reliably.

### Faster clock, more to do

Switching to a higher frequency isn't just a matter of setting the PLL:

- **Flash wait states.** Flash can't deliver instructions at 180 MHz. The CPU must wait between reads. At 3.3 V, 180 MHz needs **5 wait states** (RM0390, Table 5). Set them **before** you raise the frequency, or the CPU reads garbage.
- **Bus limits.** The APB buses must stay below their maximum frequencies (see below).
- **Over-drive.** Above 168 MHz, the chip's internal voltage regulator must be switched to its over-drive mode.

You don't have to do this by hand. **STM32CubeMX** has a graphical clock configurator: you enter the frequency you want, and it calculates the factors, checks every limit, and generates the code. You will use it from [Module 03](../03-toolchain-and-setup/README.md) on.

---

## The Clock Tree and Prescalers

The system clock (**SYSCLK**) doesn't go directly to every part of the chip. It passes through **prescalers**, which divide it for each bus. The whole structure is called the **clock tree**:

```mermaid
flowchart LR
    S["SYSCLK<br/>180 MHz"] --> A["AHB ÷ 1"]
    A --> H["HCLK 180 MHz<br/>CPU, AHB1, memories"]
    A --> P1["APB1 ÷ 4"] --> C1["PCLK1 45 MHz<br/>USART2, I2C, TIM2–7"]
    A --> P2["APB2 ÷ 2"] --> C2["PCLK2 90 MHz<br/>USART1, SPI1, ADC"]
```

| Clock | Maximum (RM0390, section 6.2) |
|-------|-------------------------------|
| HCLK (AHB) | 180 MHz |
| PCLK2 (APB2) | 90 MHz |
| PCLK1 (APB1) | 45 MHz |

Every peripheral calculates its timing from its own bus clock. If you change the system clock, the baud rate of every UART changes too, unless you reconfigure it. That is why the clock is set up once, at the beginning of the program, before anything else.

The full clock tree is Figure 14 in RM0390. It is large, so look at it after this lesson, and find the path shown above.

---

## Enabling a Peripheral's Clock

After a reset, the clocks of almost all peripherals are **off**. This saves energy, but it means that every peripheral must be switched on before it can be used. This is done in the **RCC** (reset and clock control).

The GPIO ports sit on the AHB1 bus, so their switches are in the register `RCC_AHB1ENR` (RM0390, section 6.3.10):

| Bit | Name | Port |
|-----|------|------|
| 0 | GPIOAEN | GPIOA |
| 1 | GPIOBEN | GPIOB |
| 2 | GPIOCEN | GPIOC |

To use the LED on PA5, the very first step is:

```c
RCC->AHB1ENR |= (1U << 0);   /* Switch on the clock of GPIOA */
```

Only then can the GPIOA registers be written. You will see exactly how this line works in the next lesson, [Registers](registers.md).

If you use the HAL library, the same step looks like this:

```c
__HAL_RCC_GPIOA_CLK_ENABLE();
```

> 💡 "I configured everything and nothing happens" is very often a missing clock enable. Check it first.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| A peripheral ignores all settings | Its clock isn't enabled in the RCC |
| The program crashes right after the clock is raised | The flash wait states were not set first |
| The UART sends garbage after a clock change | The baud rate was calculated for the old bus clock |
| A delay is much longer or shorter than expected | The code assumes a different system clock than the one actually configured |
| The real-time clock drifts by minutes per day | It runs from the LSI instead of an LSE crystal |

---

## Try It Yourself

1. How long is one period at 45 MHz? How many periods of the 180 MHz CPU clock fit into it?
2. Find a second set of factors (M, N, P) that produces 180 MHz from the 16 MHz HSI and respects all three limits.
3. With SYSCLK at 168 MHz, which APB1 and APB2 prescalers (1, 2, 4, 8, or 16) give the highest allowed bus frequencies?
4. How many flash wait states are needed at 84 MHz and 3.3 V? Use Table 5 in RM0390.
5. Turn your Nucleo board over and read the sticker. Does your board receive an 8 MHz HSE from the ST-LINK?

---

⬅️ [Previous: Memory: Flash & RAM](memory.md) | [⬆️ Microcontroller Basics](README.md) | [Next: Registers](registers.md) ➡️
