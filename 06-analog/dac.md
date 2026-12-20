# DAC

The ADC turns a voltage into a number. The **DAC** (digital-to-analog converter) does the opposite: you write a number, and a pin outputs the matching voltage. Not a fast on-off pattern like PWM, but a steady level anywhere between 0 V and 3.3 V. This lesson sets a voltage, generates a sine wave, and explains what a DAC output can and can't drive.

## Topics Covered

- How a DAC works
- The DAC of the STM32F446
- Output buffer and load
- Generating a sine wave
- DAC and PWM compared

## In Simple Terms

A DAC is the ADC's ruler **used the other way around**: you name a mark, and it produces that height. PWM is flicking a switch quickly; a DAC is a real **dimmer knob** that holds a steady level in between.

**Example:** send the values of a sine table one after another, and a smooth-looking wave appears on the pin, made of many tiny steps.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | DAC channel 1 on **A2** (PA4), ADC1 on **A0** (PA0) |
| 1 jumper wire | From A2 to A0, so that the ADC can measure the DAC |
| Multimeter or oscilloscope (optional) | To see the output directly |

## Wiring

Connect **A2** to **A0** on the Arduino header CN8. The [ADC](adc.md) then measures what the DAC outputs, and you can compare both numbers in the debugger.

---

## How a DAC Works

A DAC takes a number and produces the matching fraction of its reference voltage:

```text
                     value
V_out  =  VREF+ × ────────          (RM0390, section 14.3.5)
                     4096
```

| Value | Output at VREF+ = 3.3 V |
|-------|-------------------------|
| 0 | 0 V |
| 1 | 0.81 mV: one step, the same LSB as the ADC |
| 2048 | 1.65 V |
| 4095 | 3.299 V |

Inside, a typical DAC is a chain of resistors between `VREF+` and ground, like a [voltage divider](../01-electronics-basics/voltage-current-resistance.md#resistors-in-series-the-voltage-divider) with 4096 taps. The number selects which tap is connected to the output.

The output only takes on these 4096 values. A signal that should change smoothly becomes a staircase:

```text
V  │                ┌──┐
   │             ┌──┘  └──┐
   │          ┌──┘        └──┐
   │       ┌──┘              └──┐
   │    ┌──┘                    └──┐
   │ ───┘                          └───
   └──────────────────────────────────── t
       one step per new value
```

With small steps and many values per period, the staircase is very close to the smooth curve. A [low-pass filter](filtering.md#rc-low-pass-filter) after the DAC rounds off the remaining corners.

---

## The DAC of the STM32F446

| Feature | Value |
|---------|-------|
| Channels | 2, with 12 bits each (RM0390, chapter 14) |
| Pins | Channel 1 on **PA4** (A2), channel 2 on **PA5** (D13, the same pin as LD2) |
| Reference | `VREF+`, which is `VDDA`, the 3.3 V supply on the Nucleo ([ADC](adc.md#the-reference-voltage-on-the-nucleo)) |
| Settling time | A few microseconds until the output is within 1 LSB of the new value (DS10693, Table 85) |
| Extras | Hardware triggers from timers, DMA, built-in noise and triangle wave generators |

The value can be written in three formats. The examples use the 12-bit right-aligned register `DAC_DHR12R1`, which takes the number as it is: 0 to 4095.

---

## Output Buffer and Load

Each channel has an **output buffer**, a small amplifier between the resistor chain and the pin. It is on by default (`BOFF1 = 0` in `DAC_CR`).

| | Buffer on (default) | Buffer off |
|---|---|---|
| Output range | About 0.2 V to `VDDA` − 0.2 V | 0 V to `VREF+` |
| Load it can drive | At least 5 kΩ, at most 50 pF | Output resistance 15 kΩ: it needs a load of 1.5 MΩ or more for 1 % accuracy |
| Good for | Driving inputs of other circuits | Driving a high-impedance input, using the full range |

Values from DS10693, Table 85.

So with the buffer on, values below about 250 or above about 3850 don't give the expected voltage. The sine table in the example stays between 252 and 3844 for that reason.

> ⚠️ A DAC output is a **signal**, not a power supply. 5 kΩ means at most about 0.6 mA. It can't drive a speaker, a motor, or an LED properly: for those, add an amplifier or a transistor stage.

---

## Setting a Voltage with Registers

```c
RCC_APB1ENR |= (1U << 29);                 /* DACEN (RM0390, 6.3.13) */
GPIOA_MODER |= (3U << (4U * 2U));          /* PA4: analog mode */

DAC_DHR12R1 = 2048U;                       /* value for 1.65 V */
DAC_CR |= (1U << 0);                       /* EN1: channel 1 on */
```

| Register | Field | Meaning | RM0390 |
|----------|-------|---------|--------|
| `DAC_CR` | bit 0 `EN1` | Channel 1 on. The pin is connected to the DAC automatically | 14.5.1 |
| `DAC_CR` | bit 1 `BOFF1` | 1 = output buffer **off** | 14.5.1 |
| `DAC_CR` | bit 2 `TEN1` | 1 = wait for a trigger before a new value goes to the output | 14.5.1 |
| `DAC_DHR12R1` | bits 11:0 | The next value, 12-bit right-aligned | 14.5.3 |
| `DAC_DOR1` | bits 11:0 | The value at the output now, read-only | 14.5.12 |

You never write the output register `DOR` directly. You write the **data holding register** `DHR`, and the DAC copies it to `DOR`:

- **Without a trigger** (`TEN1 = 0`), one APB1 clock cycle later.
- **With a trigger** (`TEN1 = 1`), when the trigger arrives, for example an update event of TIM6. This way, the timing comes from hardware, not from when your code runs.

> 💡 The pin should be in analog mode before the channel is enabled. Otherwise its digital input stage stays connected and draws extra current (RM0390, section 14.2).

---

## Generating a Sine Wave

The [DAC sine example](../examples/06-dac-sine/README.md) uses a table of 50 values, one full sine period, centered at 2048:

```c
static const uint16_t sine[50] =
{
    2048, 2274, 2496, 2711, 2915, 3106, 3280, 3435, 3568, 3677,
    3760, 3816, 3844, 3844, 3816, 3760, 3677, 3568, 3435, 3280,
    /* ... */
};
```

The table is calculated once on a PC, so the microcontroller doesn't need `sin()` at all:

```python
import math
[round(2048 + 1800 * math.sin(2 * math.pi * i / 50)) for i in range(50)]
```

TIM6, a basic timer, interrupts 1000 times per second. The handler moves on to the next value every `divider` interrupts:

```c
void TIM6_DAC_IRQHandler(void)
{
    static uint32_t ticks;
    static uint32_t index;

    if ((TIM6_SR & (1U << 0)) != 0U)          /* UIF */
    {
        TIM6_SR = ~(1U << 0);
        if (++ticks >= divider)
        {
            ticks = 0U;
            index = (index + 1U) % 50U;
            dac_value   = sine[index];
            DAC_DHR12R1 = dac_value;
        }
    }
}
```

The frequency of the sine:

```text
                 interrupt rate            1000 Hz
frequency  =  ───────────────────────  =  ─────────  =  1 Hz      (divider = 20)
               table size × divider         50 × 20
```

While B1 is held, `divider` is 2, and the sine has 10 Hz. The interrupt is shared with the DAC's underrun error, hence the name `TIM6_DAC_IRQHandler` (position 54 in RM0390, Table 38).

With the jumper wire from A2 to A0, the main loop measures the output, and `adc_value` follows `dac_value` within a few counts.

### Faster and cleaner

An interrupt per sample is fine for a few thousand samples per second. For audio or other fast signals, the professional way needs no CPU at all:

```mermaid
flowchart LR
    T["TIM6<br/>update event<br/>(TRGO)"] -- "trigger" --> D["DAC<br/>DHR → DOR"]
    D -- "request" --> M["DMA"]
    M -- "next table value" --> D
```

TIM6 triggers the DAC (`TEN1 = 1`, `TSEL1 = 000`), and every trigger makes the DMA copy the next table value into `DHR`. The timing is then exact to the clock cycle. DMA is explained in [DMA](../11-advanced/dma.md).

### How many values per period?

A sine needs **more than two values per period**: the sampling theorem says that a signal can only be rebuilt from samples taken at more than twice its frequency. In practice, use many more. With 50 values, the steps are small enough to need only a gentle filter.

---

## DAC and PWM Compared

| | DAC | PWM + RC filter |
|---|---|---|
| Output | A real, steady voltage | Pulses, which a filter averages into a voltage with some ripple |
| Pins | Only PA4 and PA5 | Almost any timer pin |
| Channels | 2 | Many: 4 per general-purpose timer |
| Speed of change | Microseconds | Limited by the filter: much slower |
| Extra parts | None | A resistor and a capacitor |
| Good for | Audio, test signals, reference voltages | LEDs, motors, heaters, where the load averages by itself |

For an LED or a motor, PWM is the better choice: the load averages the pulses itself, and the transistor that drives it wastes almost no power when it is fully on or fully off. A DAC is the choice when you need a clean voltage.

---

## The Same with CubeMX and the HAL

1. Click **PA4** and choose **DAC_OUT1**. In *Analog → DAC*, check **OUT1 Configuration**.
2. In *Timers → TIM6*, check **Activated**. Set *Prescaler* to **15** and *Counter Period* to **999** (1 kHz at a 16 MHz timer clock).
3. In *NVIC Settings* of TIM6, enable the TIM6 interrupt. CubeMX names it after both of its sources: TIM6 and the DAC underrun errors.
4. Generate the code.

```c
/* USER CODE BEGIN 0 */
static const uint16_t sine[50] = { /* ... */ };
/* USER CODE END 0 */

  /* USER CODE BEGIN 2 */
  HAL_DAC_Start(&hdac, DAC_CHANNEL_1);
  HAL_TIM_Base_Start_IT(&htim6);
  /* USER CODE END 2 */

/* USER CODE BEGIN 4 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    static uint32_t index;

    if (htim->Instance == TIM6)
    {
        HAL_DAC_SetValue(&hdac, DAC_CHANNEL_1, DAC_ALIGN_12B_R, sine[index]);
        index = (index + 1U) % 50U;
    }
}
/* USER CODE END 4 */
```

This version writes one value per interrupt: 1000 / 50 = 20 Hz.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The output stays at 0 V | `DACEN` or `EN1` isn't set |
| The output doesn't change | `TEN1` is set, but no trigger arrives |
| The lowest and highest values give wrong voltages | The output buffer can't reach the last 0.2 V at either end |
| The voltage drops when something is connected | The load draws too much current: it must be 5 kΩ or more |
| The sine has the wrong frequency | Table size, divider, or the timer clock weren't taken into account |
| LD2 behaves strangely while DAC channel 2 is on | Channel 2 uses PA5, the LED pin |

---

## Try It Yourself

1. Write 0, 1000, 2048, 3000, and 4095 to the DAC, and measure each with a multimeter. Where does the output differ from the formula? Why?
2. Turn off the output buffer (`BOFF1 = 1`) and repeat. Then connect a 10 kΩ resistor from A2 to GND. What happens to the voltage?
3. Change the example to a triangle wave and a sawtooth wave, with tables of the same size.
4. Use DAC channel 2 on PA5 to drive LD2 directly. From which value on does the LED start to glow? Why does PWM work better for an LED?
5. Make the potentiometer from the [ADC](adc.md) lesson set the frequency of the sine.

---

⬅️ [Previous: ADC](adc.md) | [⬆️ Analog Signals](README.md) | [Next: Filtering Noisy Signals](filtering.md) ➡️
