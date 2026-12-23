# Sensors

A sensor turns something physical into a signal: a temperature, a distance, a tilt, a light level. Your code reads the signal and turns it into a number with a unit. This lesson compares the ways sensors deliver their data, reads a digital temperature sensor over I2C, and explains what resolution, accuracy, and calibration really mean.

## Topics Covered

- Analog and digital sensors
- Reading an I2C temperature sensor
- Raw values, calibration, and units
- Accuracy, precision, and sample rate

## In Simple Terms

Sensors are the microcontroller's **senses**, but each speaks its own language: one whispers a voltage, another sends numbers. **Calibration** is like knowing that your bathroom scale always shows 1 kg too much: once you know the error, you can correct it.

**Example:** the sensor returns a raw number. Using the formula from its datasheet, your code turns that into a temperature in °C.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | |
| TMP102 breakout board | A digital temperature sensor from Texas Instruments, sold on small boards by several makers |
| 4 jumper wires | |

## Wiring

| TMP102 board | Nucleo |
|--------------|--------|
| VCC (V+) | 3V3 (CN6) |
| GND | GND |
| SDA | D14 (PB9, CN5) |
| SCL | D15 (PB8, CN5) |
| ADD0 | GND |

This is the same I2C bus as in the [I2C lesson](../07-communication/i2c.md). Run the [I2C scan example](../examples/07-i2c-scan/README.md) first: it should find a device at `0x48`.

---

## How Sensors Deliver Their Data

| Kind | Output | Read with | Examples |
|------|--------|-----------|----------|
| **Analog** | A voltage that follows the measured value | The [ADC](../06-analog/adc.md) | Potentiometer, thermistor, light-dependent resistor, many gas sensors |
| **Digital, bus** | Numbers in registers | [I2C](../07-communication/i2c.md) or [SPI](../07-communication/spi.md) | Temperature, pressure, humidity, motion, and light sensors |
| **Digital, pulse** | The length or frequency of a pulse | [Input capture](../05-timers-and-pwm/input-capture.md) | Ultrasonic distance sensors, some flow sensors |
| **Digital, on/off** | A pin is high or low | [GPIO input](../04-gpio-and-interrupts/gpio-input.md) | Buttons, limit switches, reed switches, PIR motion detectors |

An analog sensor is simple and cheap. But everything between the sensor and the ADC adds error: long wires pick up noise, the reference voltage drifts, and you need the [filtering](../06-analog/filtering.md) tricks of module 06.

A digital sensor measures inside its own chip, converts the value there, and sends a finished number. The wire carries bits, and noise doesn't change bits unless it is very strong. The price is a bus protocol, and a datasheet to read.

---

## The TMP102

The TMP102 is a typical digital sensor: tiny, cheap, and with a short, clear datasheet.

| Feature | Value | TMP102 datasheet (SBOS397) |
|---------|-------|---------------------------|
| Supply | 1.4 V to 3.6 V: connects directly to the Nucleo | Pin functions |
| Interface | I2C, up to 400 kHz (and a high-speed mode) | 6.3.2 |
| Address | `0x48` to `0x4B`, selected by the ADD0 pin | Table 6-4 |
| Resolution | 12 bits, 0.0625 °C per step | 6.3.1 |
| Accuracy | Typically ±0.5 °C, at most ±2 °C, from −25 °C to 85 °C | 5.5 |
| Conversion | 4 per second by default, 10 ms each (typical) | 6.4.1, 5.5 |

| ADD0 connected to | Address |
|-------------------|---------|
| GND | `0x48` |
| V+ | `0x49` |
| SDA | `0x4A` |
| SCL | `0x4B` |

So up to four TMP102 sensors can share one bus.

### Registers

Inside the TMP102 are four 16-bit registers. A **pointer register** selects which one you read or write (datasheet, Table 6-7):

| Pointer | Register | Access |
|---------|----------|--------|
| `0x00` | Temperature | Read only |
| `0x01` | Configuration | Read and write |
| `0x02` | T<sub>LOW</sub>: lower alert limit | Read and write |
| `0x03` | T<sub>HIGH</sub>: upper alert limit | Read and write |

Reading a register takes two I2C transfers:

```text
write:  START  0x48+W  ACK  0x00 (pointer)  ACK  STOP
read:   START  0x48+R  ACK  MSB  ACK  LSB  NACK  STOP
```

The sensor remembers the pointer. After it has been set once, more reads return the same register without setting it again (datasheet, 6.3.5). After power-up, the pointer is `0x00`, the temperature.

---

## From Raw Bits to °C

The temperature register holds a **12-bit two's-complement** number in its upper 12 bits. The lowest 4 bits are always 0 in normal mode (datasheet, Tables 6-8 and 6-9):

```text
          MSB (byte 1)                 LSB (byte 2)
   T11 T10 T9 T8 T7 T6 T5 T4  │  T3 T2 T1 T0  0  0  0  0
```

One step is 0.0625 °C, so the temperature is the 12-bit count × 0.0625. A few values from the datasheet's Table 6-2:

| Temperature | 12-bit value | Count |
|-------------|--------------|-------|
| 127.9375 °C | `0x7FF` | 2047 |
| 50 °C | `0x320` | 800 |
| 25 °C | `0x190` | 400 |
| 0.25 °C | `0x004` | 4 |
| 0 °C | `0x000` | 0 |
| −0.25 °C | `0xFFC` | −4 |
| −25 °C | `0xE70` | −400 |

Negative temperatures use [two's complement](../00-prerequisites/number-systems.md), so the conversion must keep the sign:

```c
uint16_t raw    = ((uint16_t)msb << 8) | lsb;   /* for example 0x1900 at 25 °C */
int32_t  counts = (int16_t)raw / 16;            /* the 12-bit count with its sign: 400 */
int32_t  centi  = (counts * 625) / 100;         /* hundredths of a degree: 2500 = 25.00 °C */
```

- Casting to `int16_t` makes the top bit the sign bit again.
- Dividing by 16 removes the 4 empty bits. Because they are always 0, the division is exact, also for negative numbers.
- `× 625 / 100` is the same as × 6.25: one count is 6.25 hundredths of a degree.

### Integers or floats?

The Cortex-M4F has a hardware floating-point unit, so this works too:

```c
float celsius = (float)((int16_t)raw / 16) * 0.0625f;
```

The examples stay with integers in a fixed unit, here hundredths of a degree. Integer math gives the same result on every microcontroller, including those without an FPU, and printing it needs no floating-point support in the C library. Many sensor drivers do the same: they report milli-units or centi-units.

---

## Reading the Sensor

The [temperature sensor example](../examples/08-temperature-sensor/README.md) prints the temperature once per second, with the lowest and highest values since reset. Its main loop doesn't touch a single register:

```c
int32_t value;

if (tmp102_read_centi_celsius(&value) == I2C_OK)
{
    print_centi(value);                  /* "23.56" */
}
```

The sensor details live in `tmp102.c`, and the I2C transfers in `i2c.c`. [Writing a Driver](writing-a-driver.md) explains this split.

### With the HAL

```c
uint8_t bytes[2];

if (HAL_I2C_Mem_Read(&hi2c1, 0x48 << 1, 0x00, I2C_MEMADD_SIZE_8BIT, bytes, 2, 100) == HAL_OK)
{
    int16_t raw   = (int16_t)((bytes[0] << 8) | bytes[1]);
    int32_t centi = ((raw / 16) * 625) / 100;
}
```

`HAL_I2C_Mem_Read` writes the pointer, then reads, with a repeated START in between. The TMP102 accepts both ways.

---

## Resolution, Accuracy, and Precision

Three different words that are often mixed up:

| Word | Question it answers | TMP102 |
|------|---------------------|--------|
| **Resolution** | What is the smallest step the output can show? | 0.0625 °C |
| **Accuracy** | How close is the reading to the true value? | Typically ±0.5 °C, at most ±2 °C (−25 °C to 85 °C) |
| **Precision** | If nothing changes, how close are repeated readings to each other? | Shows as the noise of the last digit |

A reading of 23.5625 °C does **not** mean the room is 23.5625 °C. It means "somewhere around 23.5 °C, give or take half a degree, probably". The fine resolution is still useful: it shows small **changes** well, even when the absolute value is a bit off.

```text
              true value
                  │
 accurate,        │  ● ●●        readings close together and close to the truth
 precise          │   ●●
                  │
 precise, not     │         ●●●  close together, but all shifted: a calibration error
 accurate         │         ●●
                  │
 neither          │ ●     ●    ●
                  │   ●  ●       scattered: noise
```

### Sample rate

The TMP102 converts 4 times per second by default (datasheet, 6.4.1). Reading it faster returns the same value several times. Every sensor has such a rate: look it up before you read in a fast loop. Temperature changes slowly anyway, so once per second is plenty.

> 💡 A sensor measures its **own** temperature. Mounted next to a voltage regulator or a warm chip, it reads high. Your finger warms it within seconds. For room temperature, keep it away from heat sources.

---

## Calibration

Calibration measures the error of a sensor against something you trust, then corrects it in software.

### One-point calibration: an offset

If the sensor reads 0.4 °C too high everywhere, subtract 0.4 °C:

```c
#define OFFSET_CENTI  (-40)              /* measured against a reference thermometer */

temperature = raw_centi + OFFSET_CENTI;
```

### Two-point calibration: offset and gain

Some sensors are also off by a factor: the error grows with the value. Measure at two known points, and draw a straight line through them:

```text
                      reference_high − reference_low
corrected = ref_low + ──────────────────────────────── × (reading − reading_low)
                        reading_high − reading_low
```

Example: a temperature sensor reads 0.8 °C in ice water (true: 0 °C) and 99.0 °C in boiling water (true: about 100 °C at sea level):

```text
corrected = 0 + (100 − 0) / (99.0 − 0.8) × (reading − 0.8)
          = 1.018 × (reading − 0.8)
```

Calibration values are measured once per device, and usually stored in flash, so that they survive a reset. The STM32 does the same: the factory stores calibration values for its own [temperature sensor and reference voltage](../06-analog/adc.md#measuring-the-real-supply-voltage).

> ⚠️ Calibration can only correct errors that stay the same. It can't fix noise, and it can't make a sensor more accurate than the reference you calibrate against.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The sensor isn't found | Wrong address (check ADD0), no power, SDA and SCL swapped |
| Negative temperatures show as 4000 °C or so | The value was treated as unsigned: cast to `int16_t` before dividing |
| The temperature is 16 times too high | The 4 empty low bits weren't removed |
| The value never changes | Reading only the old pointer, or the sensor is in shutdown mode |
| The reading is a few degrees too high | The sensor sits next to something warm, or is warmed by your hand |
| The value always reads 0 °C right after power-up | The first conversion isn't finished yet (datasheet, 6.3.1) |

---

## Try It Yourself

1. Run the [temperature sensor example](../examples/08-temperature-sensor/README.md). Hold the sensor between two fingers and watch how fast it rises, then how slowly it falls.
2. Connect ADD0 to 3V3 instead of GND. What do you have to change in `main.c`?
3. Print the temperature in Fahrenheit as well: °F = °C × 9 / 5 + 32. Stay with integers.
4. Compare the reading with another thermometer. Add an offset to the driver's result, and explain why it belongs in `main.c` or in the driver.
5. Read the configuration register (`0x01`). After power-up, it should be `0x60A0` (datasheet, Tables 6-10 and 6-11). What does each bit mean?

---

[⬆️ Sensors & Actuators](README.md) | [Next: Motors](motors.md) ➡️
