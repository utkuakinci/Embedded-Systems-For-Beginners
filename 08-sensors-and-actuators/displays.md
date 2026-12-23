# Displays

A serial terminal needs a PC. A small display lets the board show its readings on its own: a temperature, a menu, a battery level. This lesson compares common display types, then drives a 128 × 64 OLED over I2C: sending commands and data, preparing the picture in a frame buffer, and drawing text, numbers, and a bar graph.

## Topics Covered

- Character LCDs and small OLED displays
- Sending commands and data
- Frame buffers
- Drawing text and values

## In Simple Terms

A display is a **whiteboard**, and the **frame buffer** is your notepad. Instead of letting everyone watch you write and erase letter by letter, you prepare the full picture on the notepad and then copy it to the whiteboard in one go.

**Example:** your code writes "23.5 °C" into the buffer in RAM and then sends the whole buffer to the OLED.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | |
| 0.96" OLED module, 128 × 64, I2C | With an SSD1306 controller and 4 pins: GND, VCC, SCL, SDA |
| Potentiometer (optional) | On A0, to move the bar graph |

## Wiring

| OLED module | Nucleo |
|-------------|--------|
| GND | GND |
| VCC | 3V3 (CN6) |
| SCL | D15 (PB8, CN5) |
| SDA | D14 (PB9, CN5) |

The same I2C bus as in the [I2C lesson](../07-communication/i2c.md). The [I2C scan example](../examples/07-i2c-scan/README.md) should find the display at `0x3C`, on some modules at `0x3D`.

---

## Kinds of Small Displays

| Display | Shows | Interface | Notes |
|---------|-------|-----------|-------|
| **Character LCD** (16 × 2, 20 × 4) | Letters from a built-in font, in a fixed grid | Parallel, often with an I2C adapter board | Cheap and easy to read. Needs a backlight. Many modules run on 5 V only |
| **Monochrome OLED** (128 × 64, 128 × 32) | Any pixel, on or off | I2C or SPI | Sharp, high contrast, no backlight. Small: 0.96" or 1.3" |
| **Color TFT** (240 × 320 and more) | Any pixel, in color | SPI, or parallel | A full picture needs a lot of RAM and bandwidth |
| **E-paper** | Any pixel, black and white (some with a third color) | SPI | Keeps the picture without power. Updates take seconds |

A character LCD is the simplest: you send the code of the letter `A`, and the display draws it from its own font. A pixel display shows anything, but your program has to draw every letter itself.

Memory decides a lot. A 128 × 64 monochrome picture needs 128 × 64 / 8 = **1024 bytes**: easy. A 240 × 320 color picture at 2 bytes per pixel needs **153 600 bytes**, more than the STM32F446's 128 KB of RAM. Programs for such displays draw in parts, or send pixels straight to the display without a full frame buffer.

---

## The SSD1306 OLED Controller

Most small monochrome OLED modules use the **SSD1306** controller from Solomon Systech. Its datasheet (Rev 1.1) ends with an application note (Rev 0.4) that covers the start-up.

### Commands and data over I2C

The controller has a 7-bit address of `0111100` (`0x3C`) or `0111101` (`0x3D`), chosen by its SA0 pin (datasheet, 8.1.5). After the address, every transfer starts with a **control byte** that says what follows:

| Control byte | Meaning |
|--------------|---------|
| `0x00` | Co = 0, D/C# = 0: all following bytes are **commands** |
| `0x40` | Co = 0, D/C# = 1: all following bytes are **display data**, written to the display's RAM |

```text
START  0x3C+W  ACK  0x00  ACK  0xAE  ACK  0xD5  ACK  0x80  ACK ...  STOP    commands
START  0x3C+W  ACK  0x40  ACK  data  ACK  data  ACK  data  ACK ...  STOP    pixels
```

So one transfer can carry a whole list of commands, or all 1024 bytes of a picture.

### How the pixels are stored

The display RAM is 128 × 64 bits, divided into **8 pages** of 8 rows each. One byte is a vertical column of 8 pixels in one page, with **bit 0 at the top** (datasheet, 8.7):

```text
            column 0   column 1   column 2  ...  column 127
          ┌──────────┬──────────┬──────────┬───┬──────────┐
 page 0   │ byte 0   │ byte 1   │ byte 2   │...│ byte 127 │   rows 0-7
 page 1   │ byte 128 │ byte 129 │ ...      │   │ byte 255 │   rows 8-15
   ...    │          │          │          │   │          │
 page 7   │ byte 896 │ ...      │          │   │ byte 1023│   rows 56-63
          └──────────┴──────────┴──────────┴───┴──────────┘

 one byte:  bit 0 ■  row 0 of the page (top)
            bit 1 ■
             ...
            bit 7 ■  row 7 of the page (bottom)
```

To switch on the pixel at column `x`, row `y`:

```c
frame[(y / 8U) * 128U + x] |= (uint8_t)(1U << (y % 8U));
```

### Starting the display

After power-up, the display is off. A list of commands sets it up (datasheet, Table 9-1, and the application note's software initialization flow):

| Command | Bytes | Meaning |
|---------|-------|---------|
| Display off | `AE` | Off while it is set up |
| Clock | `D5 80` | Clock divider and oscillator frequency (reset values) |
| Multiplex ratio | `A8 3F` | 64 rows |
| Display offset | `D3 00` | No vertical shift |
| Start line | `40` | Row 0 of the RAM is the top row |
| Charge pump | `8D 14` | Switch on the built-in charge pump, which makes the panel's high voltage from 3.3 V |
| Addressing mode | `20 00` | Horizontal: after each byte, move one column right, then wrap to the next page |
| Segment re-map | `A1` | Mirror left and right |
| COM scan direction | `C8` | Mirror top and bottom. With `A1`, the picture is turned by 180° |
| COM pins | `DA 12` | Pin layout used by 128 × 64 panels (reset value) |
| Contrast | `81 7F` | Medium brightness (reset value) |
| Show RAM | `A4` | Display the RAM content |
| Normal | `A6` | 1 = pixel on. `A7` inverts |
| Display on | `AF` | Must come after the charge pump is enabled (application note, 2.1) |

> 💡 Whether a module needs `A1` and `C8`, or `A0` and `C0`, depends on how the panel is mounted on its board. If the picture is upside down, swap them.

---

## The Frame Buffer

You could send every change straight to the display: one pixel here, one letter there. But the display only accepts whole bytes, 8 pixels at a time. To change one pixel, you would have to know the other 7. Reading them back from the display first is slow, and in SPI mode not possible at all: "Under serial mode, only write operations are allowed" (datasheet, 8.1.3).

So the program keeps a copy of the whole picture in its own RAM, the **frame buffer**:

```c
static uint8_t frame[128U * 64U / 8U];     /* 1024 bytes */
```

```mermaid
flowchart LR
    D["draw_text()<br/>draw_bar()<br/>set_pixel()"] --> F[("frame buffer<br/>1024 bytes in RAM")]
    F -- "one I2C transfer" --> O["SSD1306 RAM<br/>→ panel"]
```

Every update follows the same three steps:

1. **Clear** the buffer.
2. **Draw** everything into it.
3. **Send** the whole buffer.

The display shows the old picture until the new one is complete. No half-drawn frames, no flicker.

### Sending a frame

Set the window to the whole display, then send 1024 bytes of data. In horizontal addressing mode, the controller moves to the next page by itself at the end of each row (datasheet, 10.1.3):

```c
static const uint8_t window[] = { 0x21, 0, 127,     /* columns 0 to 127 */
                                  0x22, 0, 7 };     /* pages 0 to 7 */

i2c_send(0x3C, 0x00, window, sizeof(window));       /* commands */
i2c_send(0x3C, 0x40, frame,  sizeof(frame));        /* data */
```

How long does that take? Every byte on I2C takes 9 clock pulses, 8 bits and the ACK:

| I2C clock | 1024 bytes × 9 bits | Frames per second, at most |
|-----------|---------------------|----------------------------|
| 100 kHz | about 92 ms | about 10 |
| 400 kHz (the example: 381 kHz) | about 24 ms | about 40 |

That is why the [OLED example](../examples/08-oled-display/README.md) runs the bus in fast mode, with `CCR = 14` and the `F/S` bit set (see [I2C](../07-communication/i2c.md), exercise 3). It sends 5 frames per second, which leaves the CPU free most of the time.

---

## Drawing Text

A pixel display has no letters. The program brings its own **font**: a table with a small picture for each character. The example uses a 5 × 7 font, stored as 5 column bytes per character, in the same layout as the display (bit 0 = top):

```text
 'A'      col 0  col 1  col 2  col 3  col 4
 row 0      .      ■      ■      ■      .
 row 1      ■      .      .      .      ■
 row 2      ■      .      .      .      ■
 row 3      ■      ■      ■      ■      ■
 row 4      ■      .      .      .      ■
 row 5      ■      .      .      .      ■
 row 6      ■      .      .      .      ■
           0x7E   0x09   0x09   0x09   0x7E
```

```c
static const uint8_t font[][5] =
{
    { 0x00, 0x00, 0x00, 0x00, 0x00 },   /* ' ' (32) */
    /* ... */
    { 0x7E, 0x09, 0x09, 0x09, 0x7E },   /* 'A' (65) */
    /* ... */
};
```

The table starts with the space, ASCII 32, so the glyph of character `c` is `font[c - ' ']`. Drawing a character means setting a pixel for every 1-bit:

```c
static void draw_char(uint32_t x, uint32_t y, char c, uint32_t scale)
{
    const uint8_t *glyph = font[c - ' '];

    for (uint32_t col = 0U; col < 5U; col++)
    {
        for (uint32_t row = 0U; row < 7U; row++)
        {
            if ((glyph[col] & (1U << row)) != 0U)
            {
                /* a scale x scale block of pixels */
            }
        }
    }
}
```

`draw_text` calls it for every character and moves 6 pixels to the right each time: 5 columns plus 1 column of space. At this size, a line holds 21 characters, and the display has room for 8 lines. With `scale = 2`, every pixel becomes a 2 × 2 block, for large, easy-to-read numbers.

> 💡 The font is the biggest part of the program: 59 characters × 5 bytes = 295 bytes in flash. Fonts for bigger or nicer text quickly take kilobytes. Draw them with a font tool or take an existing one: check its license.

### Drawing values

A number is drawn by turning it into text first, the same way as `uart_putdec` in the [UART lesson](../07-communication/uart.md#printing-numbers). A value that changes all the time often reads better as a **bar**:

```c
draw_bar(0U, 48U, 128U, 12U, (pot * 128U) / 4096U);   /* x, y, width, height, filled part */
```

---

## The Same with the HAL

The HAL has no SSD1306 functions, but `HAL_I2C_Mem_Write` fits perfectly: it sends a "register address" before the data, and the control byte can play that part:

```c
/* commands */
HAL_I2C_Mem_Write(&hi2c1, 0x3C << 1, 0x00, I2C_MEMADD_SIZE_8BIT,
                  (uint8_t *)init, sizeof(init), 100);

/* the frame buffer */
HAL_I2C_Mem_Write(&hi2c1, 0x3C << 1, 0x40, I2C_MEMADD_SIZE_8BIT,
                  frame, sizeof(frame), 100);
```

In CubeMX, set I2C1 to *Fast Mode* (400 kHz) in its parameter settings.

There are many ready-made SSD1306 libraries for STM32. Writing the basics yourself once shows you what they do, and makes it easier to choose and debug one later.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| The display stays dark, but answers on the bus | The charge pump wasn't enabled, or `AF` came before `8D 14` |
| Nothing at all, I2C errors | Wrong address: `0x3C` or `0x3D`. Some modules are SPI versions |
| The picture is upside down or mirrored | `A0`/`A1` and `C0`/`C8` don't match how the panel is mounted |
| Every second row is missing, or the picture is stretched | Wrong COM pin setting (`DA`) or multiplex ratio (`A8`) for the panel size |
| Old text stays behind | The frame buffer isn't cleared before drawing |
| Letters look wrong or shifted | The font's bit order doesn't match the display (bit 0 must be the top row) |
| Updates are slow | The bus runs at 100 kHz, or the whole frame is sent far more often than it changes |

---

## Try It Yourself

1. Run the [OLED example](../examples/08-oled-display/README.md). Then send `A7` after the start-up to invert the display.
2. Draw a frame around the edge of the display with `set_pixel`.
3. Combine this example with the [temperature sensor](../examples/08-temperature-sensor/README.md): show the temperature in large digits. Both devices share the same I2C bus.
4. Only send a frame when something has changed. How many frames per second does the program send now?
5. Draw a graph of the last 128 potentiometer readings: one column per reading, the newest on the right.

---

⬅️ [Previous: Motors](motors.md) | [⬆️ Sensors & Actuators](README.md) | [Next: Writing a Driver](writing-a-driver.md) ➡️
