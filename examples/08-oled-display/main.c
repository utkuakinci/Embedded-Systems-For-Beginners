/*
 * Displays: draw text and a bar graph on a 128 x 64 SSD1306 OLED over I2C.
 *
 *   - I2C1 on PB8 (SCL, D15) and PB9 (SDA, D14), 400 kHz fast mode
 *   - The picture is drawn into a frame buffer in RAM (1024 bytes), then sent to
 *     the display in one transfer, five times per second.
 *   - Shows the time since reset, and the potentiometer on A0 as a number and a bar.
 *
 * SSD1306 facts from the Solomon Systech datasheet (Rev 1.1) and its
 * application note (Rev 0.4), which ends that document.
 *
 * Clocks: 16 MHz HSI, APB1 = 16 MHz.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)
#define RCC_APB2ENR     (*(volatile uint32_t *)0x40023844U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)

#define GPIOB_MODER     (*(volatile uint32_t *)0x40020400U)
#define GPIOB_OTYPER    (*(volatile uint32_t *)0x40020404U)
#define GPIOB_PUPDR     (*(volatile uint32_t *)0x4002040CU)
#define GPIOB_AFRH      (*(volatile uint32_t *)0x40020424U)

#define ADC1_SR         (*(volatile uint32_t *)0x40012000U)
#define ADC1_CR2        (*(volatile uint32_t *)0x40012008U)
#define ADC1_SMPR2      (*(volatile uint32_t *)0x40012010U)
#define ADC1_SQR3       (*(volatile uint32_t *)0x40012034U)
#define ADC1_DR         (*(volatile uint32_t *)0x4001204CU)

#define I2C1_CR1        (*(volatile uint32_t *)0x40005400U)
#define I2C1_CR2        (*(volatile uint32_t *)0x40005404U)
#define I2C1_DR         (*(volatile uint32_t *)0x40005410U)
#define I2C1_SR1        (*(volatile uint32_t *)0x40005414U)
#define I2C1_SR2        (*(volatile uint32_t *)0x40005418U)
#define I2C1_CCR        (*(volatile uint32_t *)0x4000541CU)
#define I2C1_TRISE      (*(volatile uint32_t *)0x40005420U)

#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)

#define SR1_SB          (1U << 0)
#define SR1_ADDR        (1U << 1)
#define SR1_BTF         (1U << 2)
#define SR1_TXE         (1U << 7)
#define SR1_AF          (1U << 10)

#define OLED_ADDRESS    0x3CU                /* 0111100: SA0 low (datasheet, 8.1.5). Some modules use 0x3D */
#define CONTROL_COMMAND 0x00U                /* control byte: Co = 0, D/C# = 0 -> a stream of commands */
#define CONTROL_DATA    0x40U                /* control byte: Co = 0, D/C# = 1 -> a stream of display data */

#define WIDTH           128U
#define HEIGHT          64U
#define TIMEOUT         100000U

/* Frame buffer: 8 pages of 128 bytes. Each byte is a column of 8 pixels, bit 0 at the top (datasheet, 8.7). */
static uint8_t frame[WIDTH * HEIGHT / 8U];

/* Watch these in the debugger */
volatile uint32_t frames_sent;
volatile uint32_t errors;
volatile uint32_t pot;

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

static void delay_ms(uint32_t ms)
{
    while (ms > 0U)
    {
        if ((SYST_CSR & (1U << 16)) != 0U)
        {
            ms--;
        }
    }
}

/* ---- I2C: only writing is needed ---- */

static uint32_t wait_sr1(uint32_t flag)
{
    for (uint32_t t = 0U; t < TIMEOUT; t++)
    {
        uint32_t status = I2C1_SR1;
        if ((status & flag) != 0U)
        {
            return 1U;
        }
        if ((status & SR1_AF) != 0U)
        {
            I2C1_SR1 = ~SR1_AF;              /* NACK */
            return 0U;
        }
    }
    return 0U;
}

static void i2c_init(void)
{
    /* PB8, PB9: AF4, open-drain, pull-up. Most OLED modules have their own pull-ups. */
    GPIOB_MODER  &= ~((3U << 16) | (3U << 18));
    GPIOB_MODER  |=  (2U << 16) | (2U << 18);
    GPIOB_OTYPER |=  (1U << 8) | (1U << 9);
    GPIOB_PUPDR  &= ~((3U << 16) | (3U << 18));
    GPIOB_PUPDR  |=  (1U << 16) | (1U << 18);
    GPIOB_AFRH   &= ~((0xFU << 0) | (0xFU << 4));
    GPIOB_AFRH   |=  (4U << 0) | (4U << 4);

    I2C1_CR1 = (1U << 15);                   /* SWRST */
    I2C1_CR1 = 0U;
    I2C1_CR2 = 16U;                          /* FREQ: 16 MHz */
    /* Fast mode, DUTY = 0: high = CCR, low = 2 x CCR cycles (RM0390, 24.6.8)
       3 x 14 x 62.5 ns = 2.6 us -> about 380 kHz */
    I2C1_CCR   = (1U << 15) | 14U;
    I2C1_TRISE = 5U;                         /* fast mode: 300 ns / 62.5 ns + 1 = 5.8 -> 5 (integer part) */
    I2C1_CR1   = (1U << 0);                  /* PE */
}

/* Sends one control byte, then `length` bytes, in a single transfer */
static uint32_t i2c_send(uint8_t address, uint8_t control, const uint8_t *data, uint32_t length)
{
    uint32_t ok;

    I2C1_CR1 |= (1U << 8);                   /* START */
    ok = wait_sr1(SR1_SB);
    if (ok != 0U)
    {
        I2C1_DR = (uint32_t)address << 1;    /* write */
        ok = wait_sr1(SR1_ADDR);
    }
    if (ok != 0U)
    {
        (void)I2C1_SR1;
        (void)I2C1_SR2;                      /* clear ADDR */
        ok = wait_sr1(SR1_TXE);
    }
    if (ok != 0U)
    {
        I2C1_DR = control;
        for (uint32_t i = 0U; (i < length) && (ok != 0U); i++)
        {
            ok = wait_sr1(SR1_TXE);
            I2C1_DR = data[i];
        }
    }
    if (ok != 0U)
    {
        ok = wait_sr1(SR1_BTF);
    }

    I2C1_CR1 |= (1U << 9);                   /* STOP */
    for (uint32_t t = 0U; (t < TIMEOUT) && ((I2C1_CR1 & (1U << 9)) != 0U); t++)
    {
    }
    if (ok == 0U)
    {
        errors++;
    }
    return ok;
}

/* ---- SSD1306 ---- */

static void oled_init(void)
{
    static const uint8_t init[] =
    {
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

    i2c_send(OLED_ADDRESS, CONTROL_COMMAND, init, sizeof(init));
}

static void oled_send_frame(void)
{
    static const uint8_t window[] =
    {
        0x21, 0, WIDTH - 1U,                 /* columns 0-127 */
        0x22, 0, (HEIGHT / 8U) - 1U,         /* pages 0-7 */
    };

    if (i2c_send(OLED_ADDRESS, CONTROL_COMMAND, window, sizeof(window)) != 0U)
    {
        /* In horizontal mode, the column pointer wraps to the next page by itself (datasheet, 10.1.3) */
        if (i2c_send(OLED_ADDRESS, CONTROL_DATA, frame, sizeof(frame)) != 0U)
        {
            frames_sent++;
        }
    }
}

/* ---- Drawing into the frame buffer ---- */

static void clear(void)
{
    for (uint32_t i = 0U; i < sizeof(frame); i++)
    {
        frame[i] = 0U;
    }
}

static void set_pixel(uint32_t x, uint32_t y)
{
    if ((x < WIDTH) && (y < HEIGHT))
    {
        frame[(y / 8U) * WIDTH + x] |= (uint8_t)(1U << (y % 8U));
    }
}

/* Draws one character with its top-left corner at (x, y), `scale` times as large */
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
                        set_pixel(x + col * scale + dx, y + row * scale + dy);
                    }
                }
            }
        }
    }
}

static void draw_text(uint32_t x, uint32_t y, const char *text, uint32_t scale)
{
    while (*text != '\0')
    {
        draw_char(x, y, *text++, scale);
        x += 6U * scale;                     /* 5 columns + 1 column of space */
    }
}

static void draw_number(uint32_t x, uint32_t y, uint32_t value, uint32_t scale)
{
    char text[11];
    uint32_t n = 0U;
    char reversed[10];

    do
    {
        reversed[n++] = (char)('0' + (value % 10U));
        value /= 10U;
    } while (value != 0U);

    for (uint32_t i = 0U; i < n; i++)
    {
        text[i] = reversed[n - 1U - i];
    }
    text[n] = '\0';
    draw_text(x, y, text, scale);
}

/* A frame from (x, y), `width` x `height`, filled `fill` pixels from the left */
static void draw_bar(uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t fill)
{
    for (uint32_t i = 0U; i < width; i++)
    {
        set_pixel(x + i, y);
        set_pixel(x + i, y + height - 1U);
    }
    for (uint32_t j = 0U; j < height; j++)
    {
        set_pixel(x, y + j);
        set_pixel(x + width - 1U, y + j);
    }
    for (uint32_t i = 0U; (i < fill) && (i < width); i++)
    {
        for (uint32_t j = 0U; j < height; j++)
        {
            set_pixel(x + i, y + j);
        }
    }
}

/* ---- ADC on A0, as in the ADC example ---- */

static void adc_init(void)
{
    GPIOA_MODER |= (3U << 0);                /* PA0: analog */
    ADC1_SMPR2  |= (7U << 0);                /* channel 0: 480 cycles */
    ADC1_SQR3    = 0U;
    ADC1_CR2    |= (1U << 0);                /* ADON */
    delay_ms(1U);
}

static uint32_t adc_read(void)
{
    ADC1_CR2 |= (1U << 30);                  /* SWSTART */
    while ((ADC1_SR & (1U << 1)) == 0U)      /* EOC */
    {
    }
    return ADC1_DR;
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 1);    /* GPIOAEN, GPIOBEN */
    RCC_APB1ENR |= (1U << 21);               /* I2C1EN */
    RCC_APB2ENR |= (1U << 8);                /* ADC1EN */

    SYST_RVR = 16000U - 1U;                  /* 1 ms at 16 MHz */
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 0);

    adc_init();
    i2c_init();
    delay_ms(100U);                          /* let the display power up */
    oled_init();

    uint32_t ticks = 0U;                     /* units of 200 ms */

    while (1)
    {
        pot = adc_read();

        clear();
        draw_text(0U, 0U, "NUCLEO-F446RE", 1U);
        draw_text(0U, 16U, "UPTIME", 1U);
        draw_number(48U, 12U, ticks / 5U, 2U);   /* seconds, twice as large */
        draw_text(0U, 36U, "A0", 1U);
        draw_number(24U, 36U, pot, 1U);
        draw_bar(0U, 48U, WIDTH, 12U, (pot * WIDTH) / 4096U);

        oled_send_frame();

        ticks++;
        delay_ms(200U);
    }
}
