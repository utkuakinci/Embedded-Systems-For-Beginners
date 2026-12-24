/*
 * Project 2: a temperature display.
 *
 * Once per second, the program reads a TMP102 sensor and shows on a 128 x 64
 * SSD1306 OLED:
 *
 *   +--------------------------------+
 *   |TEMPERATURE                ALARM|   <- ALARM only while too warm
 *   |  23.56 C                       |   <- large digits
 *   |MIN 21.50  MAX 24.12            |
 *   |      .....'''''.....''''       |   <- the last 128 seconds
 *   +--------------------------------+
 *
 * It prints the same values on the serial terminal and lights LD2 while the
 * temperature is above ALARM_ON. The alarm only switches off below ALARM_OFF:
 * with a single limit, a temperature that hovers right at it would make the
 * alarm flicker (hysteresis).
 *
 * Both chips share one I2C bus: PB8 = SCL (D15), PB9 = SDA (D14).
 *   TMP102 at 0x48, SSD1306 at 0x3C
 *
 * The I2C, TMP102, and UART drivers are the ones from the module 08 example
 * (examples/08-temperature-sensor), used unchanged: see the Makefile.
 *
 * Clocks: 16 MHz HSI.
 */

#include <stdint.h>
#include "uart.h"
#include "i2c.h"
#include "tmp102.h"
#include "oled.h"

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_BSRR      (*(volatile uint32_t *)0x40020018U)

#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)

#define LD2_PIN         5U

#define PERIOD_MS       1000U                /* one reading per second */
#define ALARM_ON        3000                 /* hundredths of a degree: 30.00 C */
#define ALARM_OFF       2900                 /* 29.00 C */

/* The graph: one pixel column per reading, at the bottom of the screen */
#define GRAPH_TOP       44U
#define GRAPH_HEIGHT    20U
#define HISTORY_LENGTH  OLED_WIDTH

/* Watch these in the debugger: hundredths of a degree */
volatile uint32_t ms_ticks;
volatile int32_t temperature;
volatile int32_t lowest  = 100000;
volatile int32_t highest = -100000;
volatile uint32_t alarm;
volatile uint32_t sensor_errors;
volatile uint32_t display_errors;

static int16_t history[HISTORY_LENGTH];      /* oldest first */
static uint32_t history_count;

void SysTick_Handler(void)
{
    ms_ticks++;
}

static void wait_ms(uint32_t ms)
{
    uint32_t start = ms_ticks;
    while ((ms_ticks - start) < ms)
    {
    }
}

/*
 * Writes hundredths of a degree as text, for example 2356 -> "23.56" and
 * -705 -> "-7.05". `text` needs room for 12 characters. Used for the display
 * and for the serial terminal, so both always show the same.
 */
static void format_centi(int32_t value, char *text)
{
    char digits[10];
    uint32_t n = 0U;
    uint32_t i = 0U;
    uint32_t magnitude;

    if (value < 0)
    {
        text[i++] = '-';
        magnitude = (uint32_t)(-value);
    }
    else
    {
        magnitude = (uint32_t)value;
    }

    uint32_t whole = magnitude / 100U;
    do
    {
        digits[n++] = (char)('0' + (whole % 10U));
        whole /= 10U;
    } while (whole != 0U);
    while (n > 0U)
    {
        text[i++] = digits[--n];
    }

    text[i++] = '.';
    text[i++] = (char)('0' + ((magnitude % 100U) / 10U));
    text[i++] = (char)('0' + (magnitude % 10U));
    text[i] = '\0';
}

static void add_to_history(int32_t value)
{
    if (history_count < HISTORY_LENGTH)
    {
        history[history_count++] = (int16_t)value;
    }
    else
    {
        /* full: drop the oldest reading. 128 moves per second cost nothing here. */
        for (uint32_t i = 1U; i < HISTORY_LENGTH; i++)
        {
            history[i - 1U] = history[i];
        }
        history[HISTORY_LENGTH - 1U] = (int16_t)value;
    }
}

/* Draws the history, scaled so that its lowest and highest values fill the graph */
static void draw_graph(void)
{
    int32_t low = history[0];
    int32_t high = history[0];

    for (uint32_t i = 1U; i < history_count; i++)
    {
        if (history[i] < low)  { low = history[i]; }
        if (history[i] > high) { high = history[i]; }
    }
    if ((high - low) < 100)                  /* show at least 1 degree, so noise stays small */
    {
        int32_t middle = (high + low) / 2;
        low = middle - 50;
        high = middle + 50;
    }

    uint32_t first_x = OLED_WIDTH - history_count;   /* newest reading at the right edge */
    for (uint32_t i = 0U; i < history_count; i++)
    {
        uint32_t above_bottom = (uint32_t)(((history[i] - low) * (int32_t)(GRAPH_HEIGHT - 1U)) / (high - low));
        oled_pixel(first_x + i, GRAPH_TOP + (GRAPH_HEIGHT - 1U) - above_bottom);
    }
}

static void draw_screen(i2c_status_t sensor_status)
{
    char text[12];

    oled_clear();
    oled_text(0U, 0U, "TEMPERATURE", 1U);
    if (alarm != 0U)
    {
        oled_text(OLED_WIDTH - 30U, 0U, "ALARM", 1U);
    }

    if (sensor_status != I2C_OK)
    {
        oled_text(0U, 14U, "SENSOR", 2U);
        oled_text(0U, 30U, "ERROR", 2U);
    }
    else
    {
        format_centi(temperature, text);
        oled_text(0U, 12U, text, 3U);        /* 18 x 24 pixels per character */
        oled_text(OLED_WIDTH - 12U, 12U, "C", 2U);

        oled_text(0U, 34U, "MIN", 1U);
        format_centi(lowest, text);
        oled_text(24U, 34U, text, 1U);
        oled_text(66U, 34U, "MAX", 1U);
        format_centi(highest, text);
        oled_text(90U, 34U, text, 1U);
    }

    draw_graph();

    if (oled_show() != I2C_OK)
    {
        display_errors++;                    /* the program carries on without a display */
    }
}

static void print_reading(void)
{
    char text[12];

    format_centi(temperature, text);
    uart_puts(text);
    uart_puts(" C   min ");
    format_centi(lowest, text);
    uart_puts(text);
    uart_puts("   max ");
    format_centi(highest, text);
    uart_puts(text);
    uart_puts((alarm != 0U) ? "   ALARM\r\n" : "\r\n");
}

static void update_alarm(int32_t value)
{
    if ((alarm == 0U) && (value >= ALARM_ON))
    {
        alarm = 1U;
    }
    else if ((alarm != 0U) && (value < ALARM_OFF))
    {
        alarm = 0U;
    }
    GPIOA_BSRR = (alarm != 0U) ? (1U << LD2_PIN) : (1U << (LD2_PIN + 16U));
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0);                /* GPIOAEN */
    GPIOA_MODER &= ~(3U << (LD2_PIN * 2U));
    GPIOA_MODER |=  (1U << (LD2_PIN * 2U));

    SYST_RVR = 16000U - 1U;                  /* 1 ms interrupt at 16 MHz */
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 1) | (1U << 0);

    uart_init();
    i2c_init();
    wait_ms(100U);                           /* the display and the first conversion need time after power-up */

    uart_puts("\r\nTemperature display\r\n");

    if (oled_init() != I2C_OK)
    {
        display_errors++;
        uart_puts("no display at 0x3C: check the wiring, or try 0x3D in oled.h\r\n");
    }
    if (tmp102_init(TMP102_ADDRESS_GND) != I2C_OK)
    {
        uart_puts("no TMP102 at 0x48: check the wiring and ADD0\r\n");
    }

    uint32_t next_reading = ms_ticks;

    while (1)
    {
        /* Wait for the next whole period. Adding PERIOD_MS to the planned time,
           not to the current time, keeps the rhythm exact even though drawing
           and sending take a while. */
        while ((int32_t)(ms_ticks - next_reading) < 0)
        {
        }
        next_reading += PERIOD_MS;

        int32_t value;
        i2c_status_t status = tmp102_read_centi_celsius(&value);

        if (status == I2C_OK)
        {
            temperature = value;
            if (value < lowest)  { lowest = value; }
            if (value > highest) { highest = value; }
            add_to_history(value);
            update_alarm(value);
            print_reading();
        }
        else
        {
            sensor_errors++;
            uart_puts("sensor error\r\n");
        }

        draw_screen(status);
    }
}
