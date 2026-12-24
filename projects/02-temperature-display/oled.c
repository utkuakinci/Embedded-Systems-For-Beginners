/*
 * SSD1306 OLED driver on top of i2c.h. See oled.h.
 *
 * The setup commands and the font are the same as in the Displays example
 * (examples/08-oled-display), which explains them in more detail.
 */

#include "oled.h"

#define CONTROL_COMMAND 0x00U                /* Co = 0, D/C# = 0: the following bytes are commands */
#define CONTROL_DATA    0x40U                /* Co = 0, D/C# = 1: the following bytes are display data */

/*
 * One I2C transfer must start with the control byte, so it is kept in front of
 * the picture: buffer[0] is the control byte, buffer[1..1024] the frame.
 * The frame has 8 pages of 128 bytes. Each byte is a column of 8 pixels,
 * bit 0 at the top (datasheet, 8.7).
 */
static uint8_t buffer[1U + (OLED_WIDTH * OLED_HEIGHT / 8U)];   /* buffer[0] is set in oled_init() */
static uint8_t *const frame = &buffer[1];

/* 5 x 7 font for the characters ' ' (32) to 'Z' (90). Each glyph: 5 columns, bit 0 = top row. */
static const uint8_t font[][5] =
{
    { 0x00, 0x00, 0x00, 0x00, 0x00 },   /* ' ' */
    { 0x00, 0x00, 0x5F, 0x00, 0x00 },   /* '!' */
    { 0x00, 0x07, 0x00, 0x07, 0x00 },   /* '"' */
    { 0x14, 0x7F, 0x14, 0x7F, 0x14 },   /* '#' */
    { 0x24, 0x2A, 0x7F, 0x2A, 0x12 },   /* '$' */
    { 0x23, 0x13, 0x08, 0x64, 0x62 },   /* '%' */
    { 0x36, 0x49, 0x55, 0x22, 0x50 },   /* '&' */
    { 0x00, 0x04, 0x03, 0x00, 0x00 },   /* ''' */
    { 0x00, 0x1C, 0x22, 0x41, 0x00 },   /* '(' */
    { 0x00, 0x41, 0x22, 0x1C, 0x00 },   /* ')' */
    { 0x14, 0x08, 0x3E, 0x08, 0x14 },   /* '*' */
    { 0x08, 0x08, 0x3E, 0x08, 0x08 },   /* '+' */
    { 0x00, 0x50, 0x30, 0x00, 0x00 },   /* ',' */
    { 0x08, 0x08, 0x08, 0x08, 0x08 },   /* '-' */
    { 0x00, 0x60, 0x60, 0x00, 0x00 },   /* '.' */
    { 0x20, 0x10, 0x08, 0x04, 0x02 },   /* '/' */
    { 0x3E, 0x51, 0x49, 0x45, 0x3E },   /* '0' */
    { 0x00, 0x42, 0x7F, 0x40, 0x00 },   /* '1' */
    { 0x42, 0x61, 0x51, 0x49, 0x46 },   /* '2' */
    { 0x21, 0x41, 0x45, 0x4B, 0x31 },   /* '3' */
    { 0x18, 0x14, 0x12, 0x7F, 0x10 },   /* '4' */
    { 0x27, 0x45, 0x45, 0x45, 0x39 },   /* '5' */
    { 0x3C, 0x4A, 0x49, 0x49, 0x30 },   /* '6' */
    { 0x01, 0x71, 0x09, 0x05, 0x03 },   /* '7' */
    { 0x36, 0x49, 0x49, 0x49, 0x36 },   /* '8' */
    { 0x06, 0x49, 0x49, 0x29, 0x1E },   /* '9' */
    { 0x00, 0x36, 0x36, 0x00, 0x00 },   /* ':' */
    { 0x00, 0x56, 0x36, 0x00, 0x00 },   /* ';' */
    { 0x08, 0x14, 0x22, 0x41, 0x00 },   /* '<' */
    { 0x14, 0x14, 0x14, 0x14, 0x14 },   /* '=' */
    { 0x00, 0x41, 0x22, 0x14, 0x08 },   /* '>' */
    { 0x02, 0x01, 0x51, 0x09, 0x06 },   /* '?' */
    { 0x32, 0x49, 0x79, 0x41, 0x3E },   /* '@' */
    { 0x7E, 0x09, 0x09, 0x09, 0x7E },   /* 'A' */
    { 0x7F, 0x49, 0x49, 0x49, 0x36 },   /* 'B' */
    { 0x3E, 0x41, 0x41, 0x41, 0x22 },   /* 'C' */
    { 0x7F, 0x41, 0x41, 0x22, 0x1C },   /* 'D' */
    { 0x7F, 0x49, 0x49, 0x49, 0x41 },   /* 'E' */
    { 0x7F, 0x09, 0x09, 0x09, 0x01 },   /* 'F' */
    { 0x3E, 0x41, 0x49, 0x49, 0x7A },   /* 'G' */
    { 0x7F, 0x08, 0x08, 0x08, 0x7F },   /* 'H' */
    { 0x00, 0x41, 0x7F, 0x41, 0x00 },   /* 'I' */
    { 0x20, 0x40, 0x41, 0x3F, 0x01 },   /* 'J' */
    { 0x7F, 0x08, 0x14, 0x22, 0x41 },   /* 'K' */
    { 0x7F, 0x40, 0x40, 0x40, 0x40 },   /* 'L' */
    { 0x7F, 0x02, 0x0C, 0x02, 0x7F },   /* 'M' */
    { 0x7F, 0x04, 0x08, 0x10, 0x7F },   /* 'N' */
    { 0x3E, 0x41, 0x41, 0x41, 0x3E },   /* 'O' */
    { 0x7F, 0x09, 0x09, 0x09, 0x06 },   /* 'P' */
    { 0x3E, 0x41, 0x51, 0x21, 0x5E },   /* 'Q' */
    { 0x7F, 0x09, 0x19, 0x29, 0x46 },   /* 'R' */
    { 0x46, 0x49, 0x49, 0x49, 0x31 },   /* 'S' */
    { 0x01, 0x01, 0x7F, 0x01, 0x01 },   /* 'T' */
    { 0x3F, 0x40, 0x40, 0x40, 0x3F },   /* 'U' */
    { 0x1F, 0x20, 0x40, 0x20, 0x1F },   /* 'V' */
    { 0x3F, 0x40, 0x38, 0x40, 0x3F },   /* 'W' */
    { 0x63, 0x14, 0x08, 0x14, 0x63 },   /* 'X' */
    { 0x03, 0x04, 0x78, 0x04, 0x03 },   /* 'Y' */
    { 0x61, 0x51, 0x49, 0x45, 0x43 },   /* 'Z' */
};

i2c_status_t oled_init(void)
{
    static const uint8_t init[] =
    {
        CONTROL_COMMAND,
        0xAE,             /* display off */
        0xD5, 0x80,       /* clock divide ratio 1, oscillator frequency 8 (reset values) */
        0xA8, 0x3F,       /* multiplex ratio: 64 rows */
        0xD3, 0x00,       /* display offset 0 */
        0x40,             /* start line 0 */
        0x8D, 0x14,       /* enable the charge pump (application note, 2.1) */
        0x20, 0x00,       /* horizontal addressing mode */
        0xA1,             /* segment re-map: column 127 -> SEG0 */
        0xC8,             /* COM scan from COM63 to COM0. A1 + C8 turn the picture by 180 degrees */
        0xDA, 0x12,       /* COM pins: alternative configuration (reset value), used by 128 x 64 modules */
        0x81, 0x7F,       /* contrast (reset value) */
        0xA4,             /* show the RAM content */
        0xA6,             /* normal, not inverted */
        0xAF,             /* display on: after the charge pump is enabled */
    };

    /* Set here, not with "= { CONTROL_DATA }": an initial value would put all
       1025 bytes in .data, which costs 1 KB of flash for a copy of 1024 zeros. */
    buffer[0] = CONTROL_DATA;

    return i2c_write(OLED_ADDRESS, init, sizeof(init));
}

void oled_clear(void)
{
    for (uint32_t i = 0U; i < (OLED_WIDTH * OLED_HEIGHT / 8U); i++)
    {
        frame[i] = 0U;
    }
}

void oled_pixel(uint32_t x, uint32_t y)
{
    if ((x < OLED_WIDTH) && (y < OLED_HEIGHT))
    {
        frame[(y / 8U) * OLED_WIDTH + x] |= (uint8_t)(1U << (y % 8U));
    }
}

static void draw_char(uint32_t x, uint32_t y, char c, uint32_t scale)
{
    if ((c >= 'a') && (c <= 'z'))
    {
        c = (char)(c - 'a' + 'A');           /* the font has capitals only */
    }
    if ((c < ' ') || (c > 'Z'))
    {
        c = '?';
    }

    const uint8_t *glyph = font[c - ' '];
    for (uint32_t col = 0U; col < 5U; col++)
    {
        for (uint32_t row = 0U; row < 7U; row++)
        {
            if ((glyph[col] & (1U << row)) != 0U)
            {
                for (uint32_t dx = 0U; dx < scale; dx++)
                {
                    for (uint32_t dy = 0U; dy < scale; dy++)
                    {
                        oled_pixel(x + col * scale + dx, y + row * scale + dy);
                    }
                }
            }
        }
    }
}

void oled_text(uint32_t x, uint32_t y, const char *text, uint32_t scale)
{
    while (*text != '\0')
    {
        draw_char(x, y, *text++, scale);
        x += 6U * scale;                     /* 5 columns + 1 column of space */
    }
}

i2c_status_t oled_show(void)
{
    static const uint8_t window[] =
    {
        CONTROL_COMMAND,
        0x21, 0, OLED_WIDTH - 1U,            /* columns 0-127 */
        0x22, 0, (OLED_HEIGHT / 8U) - 1U,    /* pages 0-7 */
    };

    i2c_status_t status = i2c_write(OLED_ADDRESS, window, sizeof(window));
    if (status == I2C_OK)
    {
        /* In horizontal mode, the column pointer wraps to the next page by itself (datasheet, 10.1.3) */
        status = i2c_write(OLED_ADDRESS, buffer, sizeof(buffer));
    }
    return status;
}
