/*
 * Sensors: read a TMP102 temperature sensor over I2C and print the temperature,
 * with the lowest and highest values so far, once per second.
 *
 * The program is split into small drivers, see the lesson "Writing a Driver":
 *   uart.c    text output to the serial terminal
 *   i2c.c     I2C1 transfers
 *   tmp102.c  the sensor: which registers to read and how to convert them
 *   main.c    what the program does, without any register addresses
 *
 * Clocks: 16 MHz HSI.
 */

#include <stdint.h>
#include "uart.h"
#include "i2c.h"
#include "tmp102.h"

#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)

/* Watch these in the debugger: hundredths of a degree */
volatile int32_t temperature;
volatile int32_t lowest  = 100000;
volatile int32_t highest = -100000;
volatile uint32_t errors;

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

/* Prints hundredths of a degree as "-12.34" */
static void print_centi(int32_t value)
{
    if (value < 0)
    {
        uart_putc('-');
        value = -value;
    }
    uart_put_uint((uint32_t)value / 100U);
    uart_putc('.');
    uint32_t fraction = (uint32_t)value % 100U;
    uart_putc((char)('0' + (fraction / 10U)));
    uart_putc((char)('0' + (fraction % 10U)));
}

static void print_status(i2c_status_t status)
{
    switch (status)
    {
    case I2C_NACK:    uart_puts("no answer at address 0x48: check the wiring and ADD0\r\n"); break;
    case I2C_TIMEOUT: uart_puts("timeout: the bus doesn't respond\r\n");                  break;
    case I2C_BUSY:    uart_puts("bus busy: SDA or SCL is held low, check the pull-ups\r\n"); break;
    default:          break;
    }
}

int main(void)
{
    SYST_RVR = 16000U - 1U;                  /* 1 ms at 16 MHz */
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 0);

    uart_init();
    i2c_init();
    delay_ms(50U);                           /* the first conversion takes up to 15 ms (datasheet, 5.5) */

    uart_puts("\r\nTMP102 temperature sensor\r\n");

    while (tmp102_init(TMP102_ADDRESS_GND) != I2C_OK)
    {
        uart_puts("TMP102 not found, trying again...\r\n");
        delay_ms(1000U);
    }

    while (1)
    {
        int32_t value;
        i2c_status_t status = tmp102_read_centi_celsius(&value);

        if (status == I2C_OK)
        {
            temperature = value;
            if (value < lowest)
            {
                lowest = value;
            }
            if (value > highest)
            {
                highest = value;
            }

            uart_puts("temperature ");
            print_centi(value);
            uart_puts(" C   (lowest ");
            print_centi(lowest);
            uart_puts(", highest ");
            print_centi(highest);
            uart_puts(")\r\n");
        }
        else
        {
            errors++;
            print_status(status);
        }

        delay_ms(1000U);
    }
}
