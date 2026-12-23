/*
 * Text output on USART2 (PA2), which the Nucleo connects to the ST-LINK's
 * virtual COM port. 115200 baud, 8N1, assumes a 16 MHz APB1 clock.
 */

#ifndef UART_H
#define UART_H

#include <stdint.h>

void uart_init(void);
void uart_putc(char c);
void uart_puts(const char *s);
void uart_put_uint(uint32_t value);

#endif
