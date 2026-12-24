/*
 * A millisecond counter on SysTick, written in C.
 *
 * The extern "C" block tells a C++ compiler that these functions use C names,
 * so that C++ code can call them. A C compiler doesn't see the block at all.
 */

#ifndef SYSTICK_H
#define SYSTICK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void     systick_init(void);       /* 1 ms interrupts at 16 MHz */
uint32_t systick_ms(void);         /* milliseconds since systick_init() */
void     systick_delay_ms(uint32_t ms);

#ifdef __cplusplus
}
#endif

#endif
