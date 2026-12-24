# Low-Power Modes

Every example so far ran the CPU at full speed all the time, even while it was only waiting for a button or a timer. On a USB cable nobody notices. On a battery, it decides whether the device lasts a week or a year. The STM32F446 has three low-power modes: **Sleep**, **Stop**, and **Standby**. Each one switches off more of the chip, saves more energy, and takes longer to wake up from. This lesson puts the board into each mode, wakes it with the RTC and with pins, and measures the current.

## Topics Covered

- Sleep, Stop, and Standby modes
- Wake-up sources
- What is lost in each mode
- Measuring current

## In Simple Terms

Low-power modes are **different depths of sleep**. **Sleep** is a short nap: you wake at once and remember everything. **Stop** is a deep sleep: waking takes longer, but you still remember. **Standby** is closing the shop for the night: it uses the least energy, but you start the day from the beginning.

**Example:** the board wakes up every minute, reads the temperature, and goes back to Stop mode, so it is asleep almost all of the time.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | |
| Multimeter | With a mA range, and ideally a µA range |

The code in this lesson comes from two examples: [Sleep and Stop](../examples/11-sleep-stop/README.md) and [Standby](../examples/11-standby/README.md).

---

## Why Sleep Saves So Much

A battery-powered device usually does a little work and then waits:

```text
current
  ▲
  │ ██           ██           ██
  │ ██           ██           ██          █ = awake: measure, compute, send
  │ ██▁▁▁▁▁▁▁▁▁▁▁██▁▁▁▁▁▁▁▁▁▁▁██▁▁▁▁▁      ▁ = asleep
  └──────────────────────────────────► time
```

The battery sees the **average** current:

```text
average = (I_awake × t_awake + I_asleep × t_asleep) / (t_awake + t_asleep)
```

Suppose your board draws 5 mA while awake (measure your own value), is awake for 50 ms every 2 seconds, and sleeps in Stop mode at 0.12 mA in between:

```text
average = (5 mA × 0.05 s + 0.12 mA × 1.95 s) / 2 s = 0.24 mA
```

Without sleeping, the average would be 5 mA, twenty times more. Once the sleep current is that low, **the time spent awake** decides the battery life. Finish the work quickly, then sleep again.

> 💡 The Nucleo itself is not a low-power board: the ST-LINK, its LEDs, and the regulators draw far more than the MCU. That is why you measure only the MCU, at jumper JP6.

---

## The Three Modes

| | Sleep | Stop | Standby |
|---|---|---|---|
| **What stops** | The CPU clock | All clocks of the 1.2 V domain. HSI, HSE, and PLLs off | The 1.2 V domain is switched off |
| **SRAM and registers** | Kept | Kept | **Lost**, except the backup domain and `PWR_CSR` |
| **Wakes up on** | Any interrupt | EXTI lines: pins, RTC wakeup or alarm, ... | WKUP pin rising edge, RTC event, NRST, IWDG |
| **After waking** | Continues after `WFI` | Continues after `WFI`, on the HSI | **Reset**: starts at `Reset_Handler` |
| **Wakeup time (typ)** | 6 CPU cycles | 12.8 µs to 113 µs, depending on settings | 325 µs, plus your startup code |
| **Current (typ, 25 °C)** | Several mA (DS10693, Table 26) | 0.06 to 0.23 mA (Table 27) | 2 to 5 µA (Table 28) |

Sources: RM0390 sections 5.3.4 to 5.3.6. Wakeup times: DS10693 Table 36.

All three are entered the same way: by executing the `WFI` instruction ("wait for interrupt"). Two bits decide which mode `WFI` means:

```mermaid
flowchart TD
    WFI["WFI"] --> SD{"SLEEPDEEP in SCB_SCR?"}
    SD -- 0 --> Sleep
    SD -- 1 --> PD{"PDDS in PWR_CR?"}
    PD -- 0 --> Stop
    PD -- 1 --> Standby
```

| Register | Address | Bit | Meaning |
|----------|---------|-----|---------|
| `SCB_SCR` | 0xE000 ED10 | 2 `SLEEPDEEP` | 0 = Sleep, 1 = deep sleep (Stop or Standby) (PM0214, 4.4.6) |
| `PWR_CR` | 0x4000 7000 | 1 `PDDS` | In deep sleep: 0 = Stop, 1 = Standby (RM0390, 5.4.1) |
| `PWR_CR` | | 0 `LPDS` | Stop: low-power regulator instead of the main regulator |
| `PWR_CR` | | 9 `FPDS` | Stop: switch the flash off too |
| `PWR_CSR` | 0x4000 7004 | 1 `SBF` | "I was in Standby mode" (RM0390, 5.4.2) |

---

## Sleep Mode

Sleep mode is the easy one. Only the CPU stops. The clocks, timers, UART, and DMA keep running, and any enabled interrupt wakes the CPU within a few cycles:

```c
SCB_SCR &= ~SCR_SLEEPDEEP;                   /* Sleep, not deep sleep */
__asm volatile ("wfi");                      /* stops here until an interrupt arrives */
```

Use it whenever the main loop has nothing to do until the next interrupt, instead of spinning in an empty loop. The [bootloader application](../examples/11-bootloader-app/main.c) does exactly that:

```c
while (1)
{
    __asm volatile ("wfi");                  /* nothing to do between interrupts */
}
```

> ⚠️ SysTick is an interrupt too. If it runs at 1 kHz with its interrupt enabled, Sleep mode only lasts one millisecond. Stop SysTick, or slow it down, when you want long sleeps. FreeRTOS has a "tickless idle" mode for this reason.

Sleep mode saves less than you might hope: the peripherals and the clock tree still draw most of the current. DS10693 Table 26 shows several milliamps at 16 MHz.

---

## Stop Mode

Stop mode switches off the fast clocks: HSI, HSE, and PLLs. Nothing runs from them any more, so the UART, timers, and DMA stop too. **SRAM and all registers are kept**, so after waking, the program continues on the line after `WFI` (RM0390, 5.3.5).

```c
static void enter_low_power(enum mode mode)
{
    uart_flush();                            /* otherwise Stop mode cuts the last character */

    if (mode == MODE_STOP)
    {
        PWR_CR &= ~PWR_CR_PDDS;              /* Stop, not Standby */
        PWR_CR |= PWR_CR_LPDS | PWR_CR_FPDS; /* low-power regulator, flash off */
        SCB_SCR |= SCR_SLEEPDEEP;
    }
    ...
    __asm volatile ("dsb");
    __asm volatile ("wfi");

    SCB_SCR &= ~SCR_SLEEPDEEP;
}
```

`LPDS` and `FPDS` trade wakeup time for current (RM0390, Table 17, and DS10693, Tables 27 and 36):

| Settings | Current (typ) | Wakeup (typ) |
|----------|---------------|--------------|
| Main regulator, flash on | 0.234 mA | 12.8 µs |
| Low-power regulator, flash on (`LPDS`) | 0.15 mA | 20.6 µs |
| Low-power regulator, flash off (`LPDS` + `FPDS`), as in the example | 0.121 mA | 112.8 µs |

There are also under-drive modes, down to 0.055 mA, with more conditions (RM0390, Table 17).

**What wakes it up:** only EXTI lines (RM0390, Table 18): a GPIO pin through EXTI, the RTC wakeup timer on line 22, the RTC alarm on line 17, and a few others.

**After waking:** the MCU always runs on the HSI (RM0390, 5.3.5). The examples use the HSI anyway. A program that runs on the PLL at 180 MHz must start the PLL again after every Stop.

> ⚠️ Stop mode is silently skipped if an EXTI pending bit or an RTC wakeup flag is still set: `WFI` returns at once and the program continues (RM0390, Table 18). Clear all those flags in their interrupt handlers.

---

## Waking Up with the RTC

To wake up after a certain time, something must keep counting while the fast clocks are off. That is the **RTC** (real-time clock), clocked by a slow oscillator that keeps running in Stop and Standby mode:

- **LSE**: a 32.768 kHz crystal. Precise. Nucleo boards marked MB1136 C-02 or later have one fitted, X2 (UM1724, section 7.9.2). The sticker is on the bottom of the board.
- **LSI**: an internal RC oscillator, about 32 kHz. Always available, but imprecise: 17 to 47 kHz (DS10693, Table 42).

The examples use the LSI. The RTC's **wakeup timer** counts down from a reload value and sets `WUTF` when it reaches 0, then starts again (RM0390, 22.3.5):

```c
RTC_WPR = 0xCAU;                             /* unlock the RTC registers */
RTC_WPR = 0x53U;

RTC_CR &= ~(1U << 10);                       /* WUTE = 0 */
while ((RTC_ISR & RTC_ISR_WUTWF) == 0U) {}   /* wait until WUTR may be written */
RTC_WUTR = WAKEUP_COUNTS - 1U;               /* 4000 counts of LSI / 16 = about 2 s */
RTC_CR = (RTC_CR & ~7U)                      /* WUCKSEL = 000: RTCCLK / 16 */
       | (1U << 14)                          /* WUTIE: wakeup interrupt */
       | (1U << 10);                         /* WUTE: start */

RTC_WPR = 0xFFU;                             /* lock again */
```

Before that, three doors must be opened, because the RTC lives in the **backup domain**, which a normal reset doesn't touch:

1. `PWREN` in `RCC_APB1ENR`, then `DBP` in `PWR_CR`: allow writes to the backup domain.
2. `LSION` in `RCC_CSR`: start the LSI. `RTCSEL = 10` and `RTCEN` in `RCC_BDCR`: clock the RTC from it (RM0390, 6.3.20).
3. The keys 0xCA and 0x53 in `RTC_WPR`: unlock the RTC registers (RM0390, 22.3.5).

The wakeup event reaches the CPU through EXTI line 22 (rising edge) and the `RTC_WKUP` interrupt, position 3 (RM0390, 22.5 and Table 38).

> 💡 With the LSI, "2 seconds" can be anything from 1.4 to 3.8 s. The examples use it anyway, because it works on every board. For a device that must wake every minute on time, use the LSE crystal.

---

## Standby Mode

Standby switches off the whole 1.2 V domain: CPU, SRAM, and almost all registers. Only the **backup domain** (RTC, its 20 backup registers, and the backup SRAM if enabled) and the wakeup logic stay powered. Waking up is a **reset** (RM0390, 5.3.6).

```c
PWR_CSR |= PWR_CSR_EWUP1 | PWR_CSR_EWUP2;    /* wakeup pins on */
rtc_wakeup_start();                          /* ... and the RTC */
PWR_CR  |= PWR_CR_CWUF;                      /* clear the wakeup flag */
PWR_CR  |= PWR_CR_PDDS;                      /* deep sleep = Standby */
SCB_SCR |= SCR_SLEEPDEEP;
__asm volatile ("wfi");                      /* the next thing that runs is Reset_Handler */
```

After the reset, `SBF` in `PWR_CSR` tells the program where it came from:

```c
uint32_t from_standby = PWR_CSR & PWR_CSR_SBF;
PWR_CR |= PWR_CR_CSBF | PWR_CR_CWUF;         /* clear both flags for next time */
```

**Wakeup sources** (RM0390, Table 19): a rising edge on a WKUP pin, the RTC (alarm, wakeup timer, tamper, timestamp), the NRST pin, or the IWDG.

The wakeup pins need care on the STM32F446:

- The datasheet calls PA0 `WKUP0` and PC13 `WKUP1` (DS10693, Table 10), while the reference manual names the enable bits `EWUP1` and `EWUP2` (RM0390, 5.4.2). The example sets both bits, so both pins work, whichever bit belongs to which pin.
- An enabled WKUP pin becomes an input with pull-down, and wakes on a **rising** edge. B1 pulls PC13 low while pressed, so the board wakes when you **release** B1.
- Enabling a WKUP pin while it is already high counts as a wakeup event (RM0390, 5.4.2). PC13 is high whenever B1 isn't pressed, so enable the pins **first**, then clear `WUF`, then enter Standby.

### What survives

| Kept | Lost |
|------|------|
| RTC and its settings, `RTC_BKP0R` to `RTC_BKP19R` | All of SRAM: global variables, the stack |
| Backup SRAM, if its regulator is enabled | All peripheral registers, the clock settings |
| `PWR_CSR` (`SBF`, `WUF`) | The CPU registers and the program position |

The [Standby example](../examples/11-standby/README.md) counts its starts twice: in `RTC_BKP0R`, which counts on, and in a RAM variable, which is 1 every time.

> ⚠️ "Backup" doesn't mean "forever". The backup domain is powered from VBAT. On the Nucleo, VBAT is connected to VDD (UM1724, Table 10, SB45), so unplugging the USB cable clears the backup registers too. A product that must keep the time without main power puts a coin cell on VBAT.

---

## Measuring Current

The Nucleo has a jumper for this: **JP6, labeled IDD**. With the jumper on, the MCU is powered normally. With the jumper off, an ammeter between its two pins carries the MCU's whole supply current (UM1724, section 7.8):

```text
   3.3 V from the regulator
           │
         ┌─┴─┐
         │ A │  ammeter (mA or µA range) in place of JP6
         └─┬─┘
           │
      STM32F446 VDD
```

1. Unplug the USB cable.
2. Remove JP6 and connect the multimeter's leads to its two pins. Choose the mA range first.
3. Plug the USB cable in, and read the current in each state.
4. When you are done, put JP6 back. Without it, the MCU has no power.

What gets in the way of a low reading:

| Effect | What to do |
|--------|------------|
| The debugger keeps clocks running in Stop mode (`DBG_STOP` in `DBGMCU_CR`, RM0390 33.16.3) | Disconnect the debugger, and power-cycle the board after debugging |
| An LED is on | Switch LD2 off before sleeping |
| Floating input pins switch back and forth | Configure unused pins as analog: that disables their input Schmitt trigger (RM0390, 7.3.12) |
| A meter on the mA range can't show 2 µA | Switch to the µA range for Standby. Note that a µA range adds a large resistance in series, so switch back before the board wakes up |
| The ADC is still on | Clear `ADON` before Stop mode (RM0390, 5.3.5) |

> 💡 A multimeter shows an average over a fraction of a second. To see the short awake pulses, you need a current probe and an oscilloscope, or a dedicated power measurement tool.

---

## The Same with HAL

| HAL function | Mode |
|--------------|------|
| `HAL_PWR_EnterSLEEPMode(PWR_MAINREGULATOR_ON, PWR_SLEEPENTRY_WFI)` | Sleep |
| `HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI)` | Stop |
| `HAL_PWR_EnterSTANDBYMode()` | Standby |
| `HAL_RTCEx_SetWakeUpTimer_IT(&hrtc, counts, RTC_WAKEUPCLOCK_RTCCLK_DIV16)` | RTC wakeup |

After Stop mode, a CubeMX project must call `SystemClock_Config()` again if it uses the PLL.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| `WFI` returns at once, the board never sleeps | An interrupt is pending: an EXTI pending bit, the RTC `WUTF` flag, or SysTick |
| The board sleeps, but never wakes from Stop | The wakeup source isn't an EXTI line, or the EXTI line or its NVIC interrupt isn't enabled |
| Standby wakes immediately | `WUF` was not cleared after enabling the wakeup pins, or a wakeup pin is already high |
| The last characters of a message are missing | Stop mode was entered before the UART finished: wait for `TC` |
| The program runs at the wrong speed after Stop mode | The MCU woke up on the HSI, and the PLL wasn't started again |
| The debugger loses the connection | Normal in Stop and Standby. Use `DBGMCU_CR` while debugging, or the "Under reset" connection |
| The current in Stop mode stays at milliamps | The debugger is connected, an LED is on, the ADC is on, or pins are floating |
| The RTC can't be configured | `DBP` not set, or the write protection keys not written |
| Backup registers are 0 after every start | The board lost power completely, or `BDRST` runs on every start |

---

## Try It Yourself

1. Run the [Sleep and Stop example](../examples/11-sleep-stop/README.md) and measure the current at JP6 in both modes. How close are you to the datasheet values?
2. Remove `FPDS` from `enter_low_power()`. Does the Stop current change on your meter?
3. Change `WAKEUP_COUNTS` so that the board wakes once a minute. Which `WUCKSEL` setting do you need, given that `RTC_WUTR` has only 16 bits?
4. In the [Standby example](../examples/11-standby/README.md), store a reading in a backup register before Standby and print it after waking up. How many bytes can the 20 backup registers hold?
5. Combine module 08 and this lesson: wake up every 10 seconds, read the [temperature sensor](../examples/08-temperature-sensor/README.md), print the value, and go back to Stop mode.

---

⬅️ [Previous: DMA](dma.md) | [⬆️ Advanced Topics](README.md) | [Next: Bootloaders](bootloader.md) ➡️
