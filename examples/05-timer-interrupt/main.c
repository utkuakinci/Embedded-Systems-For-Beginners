/*
 * Timer interrupt: TIM2 overflows every 500 ms and its interrupt toggles LD2 (PA5).
 * The main loop doesn't wait at all. It only reads B1 (PC13): while B1 is held,
 * the timer period is 100 ms instead of 500 ms.
 *
 * Timer clock: after reset the chip runs from the 16 MHz HSI and the APB1 prescaler
 * is 1, so TIM2 counts a 16 MHz clock.
 *
 *   counter clock = 16 MHz / (PSC + 1) = 16 MHz / 16000 = 1 kHz  (one tick = 1 ms)
 *   period        = (ARR + 1) ticks    = 500 ticks = 500 ms
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)  /* RCC + 0x30 */
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)  /* RCC + 0x40 */

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_ODR       (*(volatile uint32_t *)0x40020014U)
#define GPIOC_MODER     (*(volatile uint32_t *)0x40020800U)
#define GPIOC_IDR       (*(volatile uint32_t *)0x40020810U)

/* TIM2: base 0x40000000 (RM0390, section 17.4) */
#define TIM2_CR1        (*(volatile uint32_t *)0x40000000U)  /* + 0x00 control */
#define TIM2_DIER       (*(volatile uint32_t *)0x4000000CU)  /* + 0x0C interrupt enable */
#define TIM2_SR         (*(volatile uint32_t *)0x40000010U)  /* + 0x10 status */
#define TIM2_EGR        (*(volatile uint32_t *)0x40000014U)  /* + 0x14 event generation */
#define TIM2_CNT        (*(volatile uint32_t *)0x40000024U)  /* + 0x24 counter */
#define TIM2_PSC        (*(volatile uint32_t *)0x40000028U)  /* + 0x28 prescaler */
#define TIM2_ARR        (*(volatile uint32_t *)0x4000002CU)  /* + 0x2C auto-reload */

#define NVIC_ISER0      (*(volatile uint32_t *)0xE000E100U)  /* enables interrupts 0-31 */
#define NVIC_IPR_BYTE(n) (*(volatile uint8_t *)(0xE000E400U + (n)))

#define TIM2_IRQn       28U
#define LD2_PIN         5U
#define B1_PIN          13U

#define SLOW_MS         500U
#define FAST_MS         100U

volatile uint32_t tick_count;     /* incremented by the interrupt, watch it in the debugger */
volatile uint32_t loop_count;     /* shows that the main loop is free the whole time */

/* The name must match the vector table in common/startup.c exactly */
void TIM2_IRQHandler(void)
{
    if ((TIM2_SR & (1U << 0)) != 0U)          /* UIF: update (overflow) */
    {
        TIM2_SR = ~(1U << 0);                  /* clear UIF by writing 0 (rc_w0) */
        GPIOA_ODR ^= (1U << LD2_PIN);
        tick_count++;
    }
}

int main(void)
{
    /* Clocks: GPIOA, GPIOC, and TIM2 (on APB1) */
    RCC_AHB1ENR |= (1U << 0) | (1U << 2);      /* GPIOAEN, GPIOCEN */
    RCC_APB1ENR |= (1U << 0);                  /* TIM2EN */

    GPIOA_MODER &= ~(3U << (LD2_PIN * 2U));
    GPIOA_MODER |=  (1U << (LD2_PIN * 2U));    /* PA5: output */
    GPIOC_MODER &= ~(3U << (B1_PIN * 2U));     /* PC13: input */

    /* Time base */
    TIM2_PSC = 16000U - 1U;                    /* 16 MHz / 16000 = 1 kHz */
    TIM2_ARR = SLOW_MS - 1U;                   /* 500 ticks = 500 ms */
    TIM2_CR1 = (1U << 7);                      /* ARPE: a new ARR takes effect at the next update */
    TIM2_EGR = (1U << 0);                      /* UG: load PSC and ARR now, reset the counter */
    TIM2_SR  = 0U;                             /* UG also set UIF: clear it, or the interrupt fires at once */

    /* Interrupt: in the timer, then in the NVIC */
    TIM2_DIER = (1U << 0);                     /* UIE: update interrupt enable */
    NVIC_IPR_BYTE(TIM2_IRQn) = (uint8_t)(6U << 4);
    NVIC_ISER0 = (1U << TIM2_IRQn);

    TIM2_CR1 |= (1U << 0);                     /* CEN: start counting */

    while (1)
    {
        uint32_t pressed = ((GPIOC_IDR >> B1_PIN) & 1U) == 0U;
        TIM2_ARR = (pressed ? FAST_MS : SLOW_MS) - 1U;
        loop_count++;
    }
}
