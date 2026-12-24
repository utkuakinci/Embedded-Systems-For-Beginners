#include "systick.h"

#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)

static volatile uint32_t milliseconds;

/* The name must match the vector table in startup.c exactly. In C, it always does. */
void SysTick_Handler(void)
{
    milliseconds++;
}

void systick_init(void)
{
    SYST_RVR = 16000U - 1U;                       /* 1 ms at 16 MHz */
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 1) | (1U << 0); /* processor clock, interrupt, on */
}

uint32_t systick_ms(void)
{
    return milliseconds;
}

void systick_delay_ms(uint32_t ms)
{
    uint32_t start = milliseconds;
    while ((milliseconds - start) < ms)
    {
    }
}
