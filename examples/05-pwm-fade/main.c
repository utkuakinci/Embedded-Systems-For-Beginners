/*
 * PWM: LD2 (PA5) fades in and out. PA5 is not a GPIO output here: it is connected to
 * timer channel TIM2_CH1 (alternate function AF1, DS10693 Table 11), and the timer
 * switches it on and off 1000 times per second.
 *
 *   counter clock = 16 MHz / (PSC + 1) = 16 MHz / 16 = 1 MHz   (one tick = 1 us)
 *   PWM period    = ARR + 1 = 1000 ticks = 1 ms  ->  1 kHz
 *   duty cycle    = CCR1 / (ARR + 1)              ->  CCR1 = 250 gives 25 %
 *
 * The main loop polls the update flag (UIF), which is set once per PWM period, and
 * changes the duty cycle by one step every 2 periods: 0 % to 100 % takes 2 s.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)  /* + 0x20 alternate function, pins 0-7 */

#define TIM2_CR1        (*(volatile uint32_t *)0x40000000U)
#define TIM2_SR         (*(volatile uint32_t *)0x40000010U)
#define TIM2_EGR        (*(volatile uint32_t *)0x40000014U)
#define TIM2_CCMR1      (*(volatile uint32_t *)0x40000018U)  /* + 0x18 channel 1 and 2 mode */
#define TIM2_CCER       (*(volatile uint32_t *)0x40000020U)  /* + 0x20 channel enable */
#define TIM2_PSC        (*(volatile uint32_t *)0x40000028U)
#define TIM2_ARR        (*(volatile uint32_t *)0x4000002CU)
#define TIM2_CCR1       (*(volatile uint32_t *)0x40000034U)  /* + 0x34 channel 1 compare value */

#define LD2_PIN         5U
#define PWM_PERIOD      1000U        /* ticks of 1 us */
#define PERIODS_PER_STEP 2U

volatile uint32_t duty;              /* current CCR1 value, 0 to PWM_PERIOD */

int main(void)
{
    RCC_AHB1ENR |= (1U << 0);                  /* GPIOAEN */
    RCC_APB1ENR |= (1U << 0);                  /* TIM2EN */

    /* PA5: alternate function mode (10), AF1 = TIM2_CH1 */
    GPIOA_MODER &= ~(3U << (LD2_PIN * 2U));
    GPIOA_MODER |=  (2U << (LD2_PIN * 2U));
    GPIOA_AFRL  &= ~(0xFU << (LD2_PIN * 4U));
    GPIOA_AFRL  |=  (1U   << (LD2_PIN * 4U));

    /* Time base: 1 MHz ticks, 1 kHz PWM */
    TIM2_PSC = 16U - 1U;
    TIM2_ARR = PWM_PERIOD - 1U;
    TIM2_CCR1 = 0U;

    /* Channel 1: PWM mode 1 (OC1M = 110): output high while CNT < CCR1.
       OC1PE: a new CCR1 takes effect at the next update, never in the middle of a period. */
    TIM2_CCMR1 &= ~((7U << 4) | (3U << 0));    /* clear OC1M and CC1S (00 = output) */
    TIM2_CCMR1 |=  (6U << 4) | (1U << 3);      /* OC1M = 110, OC1PE */
    TIM2_CCER  |=  (1U << 0);                  /* CC1E: connect the channel to the pin */

    TIM2_CR1 = (1U << 7);                      /* ARPE */
    TIM2_EGR = (1U << 0);                      /* UG: load PSC, ARR, and CCR1 now */
    TIM2_SR  = 0U;
    TIM2_CR1 |= (1U << 0);                     /* CEN */

    int32_t  step    = 1;
    uint32_t periods = 0U;

    while (1)
    {
        if ((TIM2_SR & (1U << 0)) != 0U)       /* UIF: one PWM period has passed */
        {
            TIM2_SR = ~(1U << 0);              /* clear UIF (rc_w0) */

            if (++periods >= PERIODS_PER_STEP)
            {
                periods = 0U;
                duty = (uint32_t)((int32_t)duty + step);
                if ((duty == 0U) || (duty == PWM_PERIOD))
                {
                    step = -step;              /* turn around at 0 % and 100 % */
                }
                TIM2_CCR1 = duty;
            }
        }
    }
}
