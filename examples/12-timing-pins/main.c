/*
 * Timing pins: make the program's timing visible to a logic analyzer.
 *
 *   D7 (PA8)  high while TIM2_IRQHandler runs        -> how long the interrupt takes
 *   D8 (PA9)  toggles once per main loop iteration   -> gaps show where the main loop was interrupted
 *
 * TIM2 interrupts 1000 times per second. The handler does a fixed amount of work (a loop
 * that stands for real processing). Hold B1 and it does 10 times as much: watch the D7
 * pulses grow and the main loop lose time on D8.
 *
 * Setting a pin costs one store to GPIOx_BSRR, a few CPU cycles, so the measurement
 * hardly changes what it measures. A debugger breakpoint or a UART print would.
 *
 * Clocks: 16 MHz HSI.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_BSRR      (*(volatile uint32_t *)0x40020018U)
#define GPIOC_IDR       (*(volatile uint32_t *)0x40020810U)

#define TIM2_CR1        (*(volatile uint32_t *)0x40000000U)
#define TIM2_DIER       (*(volatile uint32_t *)0x4000000CU)
#define TIM2_SR         (*(volatile uint32_t *)0x40000010U)
#define TIM2_EGR        (*(volatile uint32_t *)0x40000014U)
#define TIM2_PSC        (*(volatile uint32_t *)0x40000028U)
#define TIM2_ARR        (*(volatile uint32_t *)0x4000002CU)

#define NVIC_ISER0      (*(volatile uint32_t *)0xE000E100U)
#define TIM2_IRQn       28U

#define ISR_PIN         8U                   /* PA8 = D7 (UM1724, Table 19) */
#define LOOP_PIN        9U                   /* PA9 = D8 */
#define B1_PIN          13U

#define PIN_HIGH(n)     (GPIOA_BSRR = (1U << (n)))
#define PIN_LOW(n)      (GPIOA_BSRR = (1U << ((n) + 16U)))

#define WORK_NORMAL     50U
#define WORK_HEAVY      500U

/* Watch these in the debugger */
volatile uint32_t interrupts;
volatile uint32_t late;                      /* the next update came before the handler finished */
volatile uint32_t result;

static void work(uint32_t amount)
{
    for (uint32_t i = 0U; i < amount; i++)
    {
        result = (result * 31U) + i;         /* stands for filtering, control, ... */
    }
}

void TIM2_IRQHandler(void)
{
    PIN_HIGH(ISR_PIN);                       /* first thing: the pulse starts */

    TIM2_SR = ~(1U << 0);                    /* clear UIF */
    interrupts++;

    uint32_t heavy = ((GPIOC_IDR & (1U << B1_PIN)) == 0U);   /* B1 pressed = low */
    work(heavy ? WORK_HEAVY : WORK_NORMAL);

    if ((TIM2_SR & (1U << 0)) != 0U)         /* UIF set again already: we took longer than 1 ms */
    {
        late++;
    }

    PIN_LOW(ISR_PIN);                        /* last thing: the pulse ends */
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 2);    /* GPIOAEN, GPIOCEN */
    RCC_APB1ENR |= (1U << 0);                /* TIM2EN */

    GPIOA_MODER &= ~((3U << (ISR_PIN * 2U)) | (3U << (LOOP_PIN * 2U)));
    GPIOA_MODER |=  (1U << (ISR_PIN * 2U)) | (1U << (LOOP_PIN * 2U));   /* outputs */

    TIM2_PSC  = 16U - 1U;                    /* 1 MHz */
    TIM2_ARR  = 1000U - 1U;                  /* 1 kHz */
    TIM2_EGR  = (1U << 0);                   /* UG */
    TIM2_SR   = 0U;
    TIM2_DIER = (1U << 0);                   /* UIE */
    NVIC_ISER0 = (1U << TIM2_IRQn);
    TIM2_CR1  = (1U << 0);                   /* CEN */

    while (1)
    {
        PIN_HIGH(LOOP_PIN);
        work(10U);
        PIN_LOW(LOOP_PIN);
        work(10U);
    }
}
