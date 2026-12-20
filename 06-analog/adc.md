# ADC

Until now, a pin was either high or low. But most of the world isn't digital: a temperature, a light level, the position of a knob, the voltage of a battery. A sensor turns such a quantity into a voltage, and the **ADC** (analog-to-digital converter) turns the voltage into a number that your program can use. This lesson reads a potentiometer and explains what the number means and how exact it is.

## Topics Covered

- What an ADC measures
- Resolution and reference voltage
- How the conversion works
- Sampling time
- Reading a potentiometer
- Converting a reading into volts
- Measuring the real supply voltage with VREFINT

## In Simple Terms

An ADC is a **ruler for voltage**. The real height can be anything, but you can only write down one of the marks. A 12-bit ADC has 4096 marks, numbered 0 to 4095. The **reference voltage** is the length of the ruler: anything above it can't be measured, and too much voltage can damage the pin.

**Example:** with a 3.3 V reference, a potentiometer turned to the middle gives a reading of about 2048, which is about 1.65 V.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | Uses ADC1 on **A0** (PA0) and the LED **LD2** |
| Potentiometer | 1 kΩ to 10 kΩ, for example the 10 kΩ one from the parts list |
| Breadboard and 3 jumper wires | |

## Wiring

A potentiometer is a [voltage divider](../01-electronics-basics/voltage-current-resistance.md#resistors-in-series-the-voltage-divider) with a knob. Its middle pin, the **wiper**, gives a voltage between its two outer pins:

```text
 3V3 (CN6) ───┐
              │
             ┌┴┐
             │ │◄──── wiper ──── A0 (PA0, CN8)
             │ │
             └┬┘
              │
 GND ─────────┘
```

| Potentiometer pin | Nucleo |
|-------------------|--------|
| One outer pin | 3V3 |
| Middle pin (wiper) | A0 |
| Other outer pin | GND |

> ⚠️ Never connect 5 V to an analog input. Use the 3V3 pin, not the 5V pin, for the potentiometer.

---

## What an ADC Measures

The ADC compares the input voltage with a **reference voltage** `VREF` and gives the result as a number:

```text
                 V_in
reading  =  ──────────── × 4096          (rounded down, at most 4095)
                VREF
```

| Term | Meaning | STM32F446 |
|------|---------|-----------|
| **Resolution** | Number of bits of the result | 12 bits: 0 to 4095. Also 10, 8, or 6 bits, which are faster |
| **Reference voltage** | The voltage that the full range stands for | `VREF+`, see below |
| **LSB** (least significant bit) | The voltage of one step: `VREF` / 4096 | 3.3 V / 4096 ≈ 0.81 mV |

So the ADC can't see a difference smaller than 0.81 mV, and every reading stands for a small range of voltages, not an exact value.

### The reference voltage on the Nucleo

The STM32F446RE in its 64-pin package has no separate `VREF+` pin: `VREF+` is connected inside the chip to `VDDA`, the analog supply (DS10693, section 6.3.21). On the Nucleo board, `VDDA` is connected to the same 3.3 V as the rest of the chip (UM1724, solder bridge SB57).

That has a consequence: **the ruler is as long as the supply voltage**. If the 3.3 V is really 3.25 V, every reading is about 1.5 % too high. The [last section](#measuring-the-real-supply-voltage) shows how to measure the real value.

### The input range

The ADC measures from 0 V to `VREF+`. A higher voltage just reads 4095, and the reading means nothing anymore. A voltage far above the supply can damage the pin (the limits are in [GPIO Input](../04-gpio-and-interrupts/gpio-input.md)). Keep analog inputs between 0 V and 3.3 V. To measure a larger voltage, such as a 12 V battery, divide it down first with a voltage divider.

---

## How the Conversion Works

The STM32's ADC is a **SAR** ADC (successive approximation register). It works like the game "guess my number" with only yes/no answers, played in the best way:

```text
Input: 1.00 V, VREF = 3.3 V

Is it above half (1.65 V)?          no   → bit 11 = 0
Is it above a quarter (0.825 V)?    yes  → bit 10 = 1
Is it above 3/8 (1.2375 V)?         no   → bit  9 = 0
...                                        12 questions, 12 bits
```

Each question takes one ADC clock cycle. Before the questions start, the ADC needs a copy of the input that stays still while it is measured. A small capacitor inside the ADC is connected to the pin and charges up to the input voltage: this is the **sampling** phase. Then the capacitor is disconnected and the questions begin:

```text
total time = sampling time + 12 cycles           (RM0390, section 13.5)
```

The STM32F446 has three ADCs (ADC1, ADC2, ADC3) and 16 external channels, plus internal channels for a temperature sensor and a reference voltage (RM0390, chapter 13). One ADC converts one channel at a time.

---

## Sampling Time

The internal capacitor charges through the resistance of your circuit. With a high resistance, it charges slowly, and if the sampling phase ends too early, the reading is too low. The sampling time is set per channel in `ADC_SMPR1` and `ADC_SMPR2` (RM0390, section 13.13.4):

| `SMP` | Sampling time | Total at 8 MHz ADC clock |
|-------|---------------|--------------------------|
| `000` | 3 cycles | 15 cycles = 1.9 µs |
| `001` | 15 cycles | 27 cycles = 3.4 µs |
| `011` | 56 cycles | 68 cycles = 8.5 µs |
| `110` | 144 cycles | 156 cycles = 19.5 µs |
| `111` | 480 cycles | 492 cycles = 61.5 µs |

Rule of thumb: for a potentiometer of a few kΩ, a long sampling time costs nothing and is always safe. For a source with a high resistance, use a long sampling time, or put a capacitor of about 100 nF from the pin to GND, which holds the voltage while the ADC takes its sample. The exact limit is Equation 1 in DS10693, section 6.3.21.

### The ADC clock

The ADC clock comes from APB2, divided by 2, 4, 6, or 8 with `ADCPRE` in `ADC_CCR`. It may be at most 36 MHz at 3.3 V (DS10693, Table 74). After reset, APB2 runs at 16 MHz and the prescaler is ÷ 2, so the ADC clock is 8 MHz.

---

## Reading a Potentiometer with Registers

The [ADC potentiometer example](../examples/06-adc-potentiometer/README.md) makes one conversion at a time, started by software:

```c
static void adc_init(void)
{
    GPIOA_MODER |= (3U << (POT_PIN * 2U));     /* PA0: analog mode (11) */
    ADC1_SMPR2  |= (7U << (CH_POT * 3U));      /* channel 0: 480 cycles */
    ADC1_CR2    |= (1U << 0);                  /* ADON: switch the ADC on */
    delay_ms(1U);                              /* power-up time tSTAB: 3 us */
}

static uint32_t adc_read(uint32_t channel)
{
    ADC1_SQR3 = channel;                       /* SQ1: the only channel in the sequence */
    ADC1_CR2 |= (1U << 30);                    /* SWSTART: start the conversion */
    while ((ADC1_SR & (1U << 1)) == 0U)        /* EOC: wait until it is complete */
    {
    }
    return ADC1_DR;                            /* reading DR also clears EOC */
}
```

| Register | Field | Meaning | RM0390 |
|----------|-------|---------|--------|
| `RCC_APB2ENR` | bit 8 `ADC1EN` | Clock of ADC1 | 6.3.14 |
| `GPIOx_MODER` | `11` | Analog mode: the pin's digital input is switched off | 7.4.1 |
| `ADC_CR2` | bit 0 `ADON` | ADC on | 13.13.3 |
| `ADC_CR2` | bit 30 `SWSTART` | Start a conversion | 13.13.3 |
| `ADC_SR` | bit 1 `EOC` | End of conversion | 13.13.1 |
| `ADC_SQR3` | bits 4:0 `SQ1` | Channel of the first (here: only) conversion | 13.13.11 |
| `ADC_DR` | bits 15:0 | The result, right-aligned: 0 to 4095 | 13.13.14 |

The ADC can convert a **sequence** of up to 16 channels, one after another. Its length is in `ADC_SQR1`. Its reset value 0 means "one conversion", which is all this example needs.

> 💡 Analog mode switches off the Schmitt trigger of the pin. A voltage between the logic thresholds would otherwise make it draw extra current (DS10693, section 6.3.7). Every ADC pin should be in analog mode.

The main loop uses the result twice:

```c
raw        = adc_read(CH_POT);
millivolts = (raw * vdda_mv) / 4095U;
TIM2_CCR1  = raw;                          /* the PWM from the last module, 4096 steps */
```

Turn the knob, and LD2 follows: the PWM timer has `ARR = 4095`, so the ADC reading can be used as the duty cycle directly.

---

## Converting a Reading into Volts

```c
millivolts = (raw * 3300U) / 4095U;
```

- **Calculate in millivolts with integers.** No floating point is needed, and the result is exact enough: one step is less than 1 mV.
- **Multiply first, then divide.** `raw / 4095 * 3300` is 0 for every reading below 4095, because integer division rounds down.
- **4095 or 4096?** Dividing by 4096 is the exact formula, and dividing by 4095 makes the highest reading show the full 3300 mV. The difference is less than one step: use either one, but know that it doesn't matter.

### How exact is it?

The datasheet gives the **total unadjusted error** (TUE): the largest difference between the reading and the ideal value, all errors included. For the STM32F446, it is a few LSB, depending on the ADC clock (DS10693, Tables 75 to 77). On top of that come the noise on your wires and the error of the reference voltage.

In practice: the last one or two bits of a reading jump around, and you need [filtering](filtering.md) to get a steady value.

---

## The Same with CubeMX and the HAL

1. Click **PA0** and choose **ADC1_IN0**.
2. In *Analog → ADC1*, check **IN0**. Under *ADC_Regular_ConversionMode → Rank 1*, set *Sampling Time* to **480 Cycles**.
3. Generate the code.

```c
  /* USER CODE BEGIN 3 */
  HAL_ADC_Start(&hadc1);
  if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK)    /* wait at most 10 ms */
  {
      uint32_t raw = HAL_ADC_GetValue(&hadc1);
      uint32_t millivolts = (raw * 3300U) / 4095U;
  }
  HAL_ADC_Stop(&hadc1);
  HAL_Delay(100);
  /* USER CODE END 3 */
```

The HAL has other ways to read, which you will need later:

| Function | When |
|----------|------|
| `HAL_ADC_Start()` + `HAL_ADC_PollForConversion()` | One conversion now, waiting for it: this lesson |
| `HAL_ADC_Start_IT()` + `HAL_ADC_ConvCpltCallback()` | The conversion ends with an interrupt |
| `HAL_ADC_Start_DMA()` | Several channels, or a steady stream of samples, copied to memory without the CPU |

---

## Measuring the Real Supply Voltage

Inside the chip, there is a reference voltage that doesn't depend on the supply: **VREFINT**, about 1.21 V (DS10693, Table 83). It is connected to ADC1 channel 17. ST measured it on every chip in the factory, at 3.3 V, and stored the result in a read-only memory location:

```c
#define VREFIN_CAL  (*(const volatile uint16_t *)0x1FFF7A2AU)   /* DS10693, Table 84 */
```

If `VDDA` is lower than 3.3 V, the ruler is shorter, and VREFINT reads a higher number. So:

```text
           3300 mV × VREFIN_CAL
VDDA  =  ──────────────────────
            VREFINT reading
```

The example does this once per second:

```c
ADC_CCR    |= (1U << 23);                             /* TSVREFE: switch on VREFINT */
ADC1_SMPR1 |= (7U << ((CH_VREFINT - 10U) * 3U));      /* channel 17: 480 cycles */

vref_raw = adc_read(CH_VREFINT);
vdda_mv  = (3300U * VREFIN_CAL) / vref_raw;
```

VREFINT needs a sampling time of at least 10 µs (DS10693, Table 83). With 480 cycles at 8 MHz, the example uses 60 µs.

> 💡 This is how battery-powered devices measure their own battery: without any extra parts, through the internal reference.

### The temperature sensor

The same `TSVREFE` bit also switches on a temperature sensor on channel 18. Its calibration values for 30 °C and 110 °C are at `0x1FFF7A2C` and `0x1FFF7A2E` (DS10693, Table 81). It measures the temperature of the **chip**, not of the room, which is a few degrees warmer, and it is meant to detect changes rather than to give an exact value.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The reading is always 0 | `ADC1EN` or `ADON` isn't set, or the wrong channel is in `SQ1` |
| The reading never changes | The pin isn't connected to the wiper, or the wrong pin is used: A0 is PA0, channel 0 |
| `adc_read()` never returns | `SWSTART` was set before `ADON`, so no conversion started |
| The reading is too low with a high-resistance source | The sampling time is too short |
| All readings are off by a few percent | The supply isn't exactly 3.3 V: measure it with VREFINT |
| The calculated voltage is 0 most of the time | The division came before the multiplication |
| The last digits jump around | That is normal noise: [filter](filtering.md) it |
| The reading is stuck at 4095 | The input is above 3.3 V: divide it down |

---

## Try It Yourself

1. Turn the potentiometer to the middle. What does the multimeter show on A0, and what does `millivolts` show? How large is the difference in LSB?
2. Set the sampling time to 3 cycles. Do the readings change? Now add a 100 kΩ resistor between the wiper and A0, and compare 3 and 480 cycles.
3. Switch the resolution to 8 bits (`RES = 10` in `ADC_CR1`, bits 25:24). What is the highest reading now, and how large is one step?
4. Read `vdda_mv` while the board is powered from different USB ports or a USB hub. Does it change?
5. Read the temperature sensor on channel 18 and calculate the temperature with the two calibration values. Then hold your finger on the chip.

---

[⬆️ Analog Signals](README.md) | [Next: DAC](dac.md) ➡️
