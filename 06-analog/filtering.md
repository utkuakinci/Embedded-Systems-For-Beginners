# Filtering Noisy Signals

Read the potentiometer from the [ADC](adc.md) lesson a few hundred times without touching it, and the readings won't all be the same. They jump around the true value by a few counts. This lesson shows where that noise comes from, how to measure it, and how to reduce it: in software with two simple filters, and in hardware with a resistor and a capacitor. Every filter has a price, and you will see what it is.

## Topics Covered

- Where noise comes from
- Measuring noise
- Moving average
- Exponential filter
- RC low-pass filter
- Turning PWM into a voltage
- The cost: delay

## In Simple Terms

Filtering is like **judging a restaurant by many reviews instead of one**. A single angry review may be bad luck; the average tells you more. But if the cook changes today, the average needs a while to show it: a smoother value reacts more **slowly**.

**Example:** the raw potentiometer reading jumps between 2040 and 2056. The average of 16 samples stays much closer to 2048.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | |
| Potentiometer | Wired as in [ADC](adc.md#wiring): 3V3, A0, GND |
| 10 kΩ resistor and 1 µF capacitor (optional) | For the RC filter at the end |

---

## Where Noise Comes From

Every measured voltage carries small, unwanted changes. Common sources:

| Source | What it looks like |
|--------|--------------------|
| **Digital switching** on the board: the CPU, the LED, USB | Fast, small spikes |
| **The supply voltage** | Since the ADC's reference is the supply, any ripple on it moves every reading |
| **Wires as antennas** | Long, loose wires pick up fields from the surroundings. Touching them makes it worse |
| **Mains hum** | A steady wave at 50 Hz (60 Hz in some countries), from the power lines in the walls |
| **The sensor itself** | Many sensors have noise in their own output |
| **The ADC** | Its own small errors, and the rounding to whole steps |

Some of it can be reduced at the source: short wires, a capacitor of 100 nF from the analog input to GND, a clean supply. What remains, you filter.

---

## Measuring Noise

To know whether a filter helps, measure the noise first. The [filtering example](../examples/06-filtering/README.md) samples the potentiometer once per millisecond, and for every 1000 samples records the difference between the highest and the lowest value, the **peak-to-peak** noise:

```c
range_add(&r_raw, raw);
range_add(&r_avg, average);
range_add(&r_ema, smoothed);

if (++samples >= 1000U)
{
    raw_pp      = r_raw.max - r_raw.min;
    average_pp  = r_avg.max - r_avg.min;
    smoothed_pp = r_ema.max - r_ema.min;
    /* ... start again */
}
```

Keep the potentiometer still and watch `raw_pp`, `average_pp`, and `smoothed_pp` in **Live Expressions**. How large `raw_pp` is depends on your setup: a few counts on a short, tidy breadboard, much more with long wires.

---

## Moving Average

The simplest filter: the average of the last N samples.

```text
samples   2041  2050  2046  2055  2043  2048  2052  2044  ...
          └──────────── last 16 ────────────┘
average = sum / 16
```

Adding up all N samples every time would be slow. Instead, keep a **running sum**: add the new sample, subtract the oldest one, which is stored in a ring buffer:

```c
#define AVG_N  16U                       /* power of 2: the division becomes a shift */

sum = sum - window[next] + raw;          /* replace the oldest sample */
window[next] = raw;
next = (next + 1U) % AVG_N;
average = sum / AVG_N;
```

How much does it help? If the noise is random, averaging N samples reduces it by about **√N**:

| N | Noise reduced to about | Memory |
|---|------------------------|--------|
| 4 | 1/2 | 4 samples |
| 16 | 1/4 | 16 samples |
| 64 | 1/8 | 64 samples |

To halve the noise again, you need four times as many samples.

> 💡 A moving average over exactly one mains period removes the mains hum completely: the wave adds up to zero over a full period. With one sample per millisecond, that is 20 samples for 50 Hz.

> 💡 Start the window with the first reading instead of zeros. Otherwise the average climbs slowly from 0 after every start.

---

## Exponential Filter

The exponential filter (also called exponential moving average, or EMA) needs no buffer at all. Each new sample moves the result a fixed fraction **α** of the way toward it:

```text
smoothed = smoothed + α × (raw − smoothed)
```

| α | Behavior |
|---|----------|
| 1 | No filtering: `smoothed = raw` |
| 1/8 | Each sample counts one eighth |
| 1/64 | Very smooth, very slow |

### In integers

With α = 1/8, the filter needs a division, and integer division throws away the remainder each time. The trick is to keep the value **8 times larger**, so that three extra bits after the point are kept:

```c
#define EMA_SHIFT  3U                    /* alpha = 1/8 */

ema_scaled = ema_scaled + raw - (ema_scaled >> EMA_SHIFT);
smoothed   = ema_scaled >> EMA_SHIFT;
```

This is the same formula multiplied by 8: `8 × smoothed` grows by `raw − smoothed`. Without the extra bits, a filter with a small α can get stuck a few counts away from the true value, because the remaining difference divided by 8 rounds down to 0.

Choosing α as 1/2, 1/4, 1/8, ... turns every division into a shift, which takes one instruction.

---

## Moving Average or Exponential Filter?

| | Moving average (N = 16) | Exponential (α = 1/8) |
|---|---|---|
| Memory | N samples | One variable |
| Computation | One addition, one subtraction, one shift | The same |
| After a step | Reaches the new value after exactly N samples | 63 % after about 8 samples, 95 % after about 23, never quite 100 % |
| A single spike | Is spread over N samples, at 1/N of its size | Is reduced to α of its size, then fades away |
| Good for | Removing hum at a known frequency, fixed delay | Small microcontrollers, easy tuning |

For single large outliers, like a spike from a motor switching on, both filters still let part of the spike through. A **median filter**, which sorts the last 3 or 5 samples and takes the middle one, removes such outliers completely.

---

## The Cost: Delay

A filter can't tell noise from a real change. Both are "the reading is different from before". To ignore noise, it has to ignore real changes for a while too:

```text
raw       ─────────┐
                   └───────────────────────      the knob is turned at once
smoothed  ─────────╲
                    ╲___
                        ‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾      the filter follows slowly
                   |← delay →|
```

Turn the potentiometer quickly in the example, and watch `average` and `smoothed` arrive after `raw`. At one sample per millisecond, both delays are short: about 8 to 16 ms. Stronger filtering means more delay.

So choose the filter for the job:

- **A display** of a temperature: strong filtering, a delay of a second doesn't matter.
- **A control loop**, like a motor speed controller: only light filtering, because a late value makes the control unstable.
- **A button or a limit switch**: no averaging, but [debouncing](../04-gpio-and-interrupts/debouncing.md), which is a filter for digital signals.

---

## RC Low-Pass Filter

The same smoothing can be done before the signal reaches the pin, with a resistor and a capacitor. You already used one to [debounce a button](../04-gpio-and-interrupts/debouncing.md#debouncing-with-a-capacitor):

```text
signal ───[ R ]───┬─── to the ADC pin
                  │
                 ═╪═ C
                  │
                 GND
```

The capacitor needs time to charge and discharge through R, so fast changes are smoothed out and slow ones pass. The boundary is the **cutoff frequency**:

```text
            1
f_c  =  ─────────          time constant  τ = R × C
         2π × R × C
```

| R | C | τ | f_c |
|---|---|---|-----|
| 1 kΩ | 100 nF | 0.1 ms | 1.6 kHz |
| 10 kΩ | 100 nF | 1 ms | 160 Hz |
| 10 kΩ | 1 µF | 10 ms | 16 Hz |

Signals well below `f_c` pass almost unchanged. Signals well above it are reduced: ten times higher, about ten times smaller.

An RC filter in front of the ADC has a second job. The ADC only takes samples, and a fast noise signal between two samples can show up as a slow, false signal in the readings. This is called **aliasing**, and no software filter can remove it afterwards, because the information is already lost. A hardware filter that removes everything above half the sampling rate prevents it.

> 💡 The capacitor also helps the ADC directly: it holds the voltage steady while the ADC's sampling capacitor takes its charge ([Sampling Time](adc.md#sampling-time)).

---

## Turning PWM into a Voltage

The [PWM](../05-timers-and-pwm/pwm.md) lesson promised this: an RC filter turns a PWM signal into a steady voltage of about duty cycle × 3.3 V.

```text
PA5 (TIM2_CH1, PWM) ───[ 10 kΩ ]───┬─── A0 (PA0, ADC)
                                   │
                                 ═╪═ 1 µF
                                   │
                                  GND
```

The voltage isn't perfectly flat. It rises a little during each pulse and falls a little between pulses. This **ripple** is, as long as the PWM frequency is much higher than `f_c`:

```text
                3.3 V × D × (1 − D)
ripple   ≈   ─────────────────────────          D = duty cycle, f = PWM frequency
                    f × R × C
```

With 1 kHz PWM at 50 %, 10 kΩ, and 1 µF: 3.3 × 0.25 / (1000 × 0.01) ≈ 80 mV. Two ways to reduce it:

- **A higher PWM frequency.** At 16 kHz, the ripple is 16 times smaller, without any extra delay.
- **A larger RC.** The ripple goes down, but the voltage needs longer to follow a new duty cycle: about 5τ, 50 ms here.

This is the cheapest DAC there is: one timer pin, a resistor, and a capacitor. It is slower and less clean than the [real DAC](dac.md), but it works on almost any pin.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The filtered value climbs slowly after every start | The filter started at 0 instead of the first reading |
| The exponential filter stops a few counts away from the true value | Integer division without extra fractional bits |
| The filtered value reacts too slowly | Too much filtering for the job: smaller N, or larger α |
| A regular wave remains after filtering | Mains hum or aliasing: average over a full mains period, or add an RC filter before the ADC |
| The moving average jumps to nonsense after a while | The running sum overflowed, or `next` ran past the end of the buffer |
| A filter helps little | The noise isn't random: a spike or a steady hum isn't reduced by √N |

---

## Try It Yourself

1. Run the example and note `raw_pp`, `average_pp`, and `smoothed_pp`. Touch the potentiometer's wires. How do the three numbers change?
2. Change `AVG_N` to 4 and 64. Does `average_pp` follow the √N rule?
3. Change `EMA_SHIFT` to 1 and 6. How do the noise and the delay change?
4. Remove the extra bits from the exponential filter (`smoothed += (raw - smoothed) / 8`, with signed numbers). Turn the potentiometer slowly. Does `smoothed` ever reach `raw` exactly?
5. Build the PWM DAC from the last section, with TIM2 on PA5 and the ADC on A0. Measure the voltage for duty cycles of 25 %, 50 %, and 75 %, and compare it with duty cycle × `vdda_mv`.

---

⬅️ [Previous: DAC](dac.md) | [⬆️ Analog Signals](README.md)
