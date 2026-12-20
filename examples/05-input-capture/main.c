/*
 * Input capture: the board measures a signal that it generates itself.
 *
 *   TIM2_CH1 on PA5 (D13, also LD2)  generates PWM: 100 Hz, 25 % duty cycle
 *   a jumper wire connects D13 to D12
 *   TIM3_CH1 on PA6 (D12)            captures the counter value on every edge
 *
 * From the captured values, the interrupt calculates
 *   period_us  time from one rising edge to the next   (expected: 10000)
 *   high_us    time from a rising edge to the falling edge (expected: 2500)
 * Each press of B1 (PC13) changes the duty cycle: 25 %, 50 %, 75 %, 25 %, ...
 *
 * Both timers count 1 MHz ticks (16 MHz / 16), so one tick = 1 us.
 * TIM3 is a 16-bit timer: it wraps around after 65536 us. Subtracting two uint16_t
 * values still gives the right difference across a wrap, as long as the time between
 * the two edges is shorter than 65536 us.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_IDR       (*(volatile uint32_t *)0x40020010U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)
#define GPIOC_MODER     (*(volatile uint32_t *)0x40020800U)
#define GPIOC_IDR       (*(volatile uint32_t *)0x40020810U)

/* TIM2 (base 0x40000000): PWM output */
#define TIM2_CR1        (*(volatile uint32_t *)0x40000000U)
#define TIM2_SR         (*(volatile uint32_t *)0x40000010U)
#define TIM2_EGR        (*(volatile uint32_t *)0x40000014U)
#define TIM2_CCMR1      (*(volatile uint32_t *)0x40000018U)
#define TIM2_CCER       (*(volatile uint32_t *)0x40000020U)
#define TIM2_PSC        (*(volatile uint32_t *)0x40000028U)
#define TIM2_ARR        (*(volatile uint32_t *)0x4000002CU)
#define TIM2_CCR1       (*(volatile uint32_t *)0x40000034U)

/* TIM3 (base 0x40000400): input capture, same register offsets */
#define TIM3_CR1        (*(volatile uint32_t *)0x40000400U)
#define TIM3_DIER       (*(volatile uint32_t *)0x4000040CU)
#define TIM3_SR         (*(volatile uint32_t *)0x40000410U)
#define TIM3_EGR        (*(volatile uint32_t *)0x40000414U)
#define TIM3_CCMR1      (*(volatile uint32_t *)0x40000418U)
#define TIM3_CCER       (*(volatile uint32_t *)0x40000420U)
#define TIM3_PSC        (*(volatile uint32_t *)0x40000428U)
#define TIM3_ARR        (*(volatile uint32_t *)0x4000042CU)
#define TIM3_CCR1       (*(volatile uint32_t *)0x40000434U)

#define NVIC_ISER0      (*(volatile uint32_t *)0xE000E100U)
#define NVIC_IPR_BYTE(n) (*(volatile uint8_t *)(0xE000E400U + (n)))

#define TIM3_IRQn       29U
#define PWM_PIN         5U           /* PA5 = D13 */
#define CAPTURE_PIN     6U           /* PA6 = D12 */
#define B1_PIN          13U
#define PWM_PERIOD      10000U       /* 10 000 us = 100 Hz */

/* Results, written by the interrupt: watch them in the debugger */
volatile uint32_t period_us;
volatile uint32_t high_us;
volatile uint32_t capture_count;
volatile uint32_t missed_count;      /* overcaptures: an edge came before the last one was read */

static uint16_t last_rise;

void TIM3_IRQHandler(void)
{
    uint32_t sr = TIM3_SR;

    if ((sr & (1U << 1)) != 0U)                /* CC1IF: an edge was captured */
    {
        uint16_t now = (uint16_t)TIM3_CCR1;    /* reading CCR1 also clears CC1IF */

        if ((sr & (1U << 9)) != 0U)            /* CC1OF: overcapture */
        {
            TIM3_SR = ~(1U << 9);
            missed_count++;
        }

        /* Both edges are captured. The pin is already at its new level, so it tells which edge it was. */
        if (((GPIOA_IDR >> CAPTURE_PIN) & 1U) != 0U)
        {
            period_us = (uint16_t)(now - last_rise);   /* rising edge: one full period since the last one */
            last_rise = now;
        }
        else
        {
            high_us = (uint16_t)(now - last_rise);     /* falling edge: end of the high time */
        }
        capture_count++;
    }
}

static void pwm_init(void)
{
    GPIOA_MODER &= ~(3U << (PWM_PIN * 2U));
    GPIOA_MODER |=  (2U << (PWM_PIN * 2U));    /* alternate function */
    GPIOA_AFRL  &= ~(0xFU << (PWM_PIN * 4U));
    GPIOA_AFRL  |=  (1U   << (PWM_PIN * 4U));  /* AF1 = TIM2_CH1 */

    TIM2_PSC   = 16U - 1U;                     /* 1 MHz */
    TIM2_ARR   = PWM_PERIOD - 1U;              /* 100 Hz */
    TIM2_CCR1  = PWM_PERIOD / 4U;              /* 25 % */
    TIM2_CCMR1 &= ~((7U << 4) | (3U << 0));
    TIM2_CCMR1 |=  (6U << 4) | (1U << 3);      /* PWM mode 1, OC1PE */
    TIM2_CCER  |=  (1U << 0);                  /* CC1E */
    TIM2_CR1   = (1U << 7);                    /* ARPE */
    TIM2_EGR   = (1U << 0);                    /* UG */
    TIM2_SR    = 0U;
    TIM2_CR1  |= (1U << 0);                    /* CEN */
}

static void capture_init(void)
{
    GPIOA_MODER &= ~(3U << (CAPTURE_PIN * 2U));
    GPIOA_MODER |=  (2U << (CAPTURE_PIN * 2U));    /* alternate function */
    GPIOA_AFRL  &= ~(0xFU << (CAPTURE_PIN * 4U));
    GPIOA_AFRL  |=  (2U   << (CAPTURE_PIN * 4U));  /* AF2 = TIM3_CH1 */

    TIM3_PSC = 16U - 1U;                       /* 1 MHz: one tick = 1 us */
    TIM3_ARR = 0xFFFFU;                        /* count the full 16-bit range */
    TIM3_EGR = (1U << 0);                      /* UG: load PSC now */

    /* CC1S = 01: channel 1 is an input, connected to TI1 (the pin PA6). No prescaler, no filter. */
    TIM3_CCMR1 &= ~0xFFU;
    TIM3_CCMR1 |=  (1U << 0);

    /* CC1P = 1 and CC1NP = 1: capture on both edges. CC1E: enable the capture. */
    TIM3_CCER |= (1U << 1) | (1U << 3) | (1U << 0);

    TIM3_SR   = 0U;
    TIM3_DIER = (1U << 1);                     /* CC1IE: interrupt on every capture */
    NVIC_IPR_BYTE(TIM3_IRQn) = (uint8_t)(4U << 4);
    NVIC_ISER0 = (1U << TIM3_IRQn);

    TIM3_CR1 = (1U << 0);                      /* CEN */
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 2);      /* GPIOAEN, GPIOCEN */
    RCC_APB1ENR |= (1U << 0) | (1U << 1);      /* TIM2EN, TIM3EN */
    GPIOC_MODER &= ~(3U << (B1_PIN * 2U));     /* PC13: input */

    pwm_init();
    capture_init();

    static const uint32_t duties[] = { PWM_PERIOD / 4U, PWM_PERIOD / 2U, (PWM_PERIOD * 3U) / 4U };
    uint32_t index   = 0U;
    uint32_t last_b1 = 1U;

    while (1)
    {
        /* Read B1 once per PWM period (10 ms). Sampling this slowly also skips the bounce. */
        if ((TIM2_SR & (1U << 0)) != 0U)
        {
            TIM2_SR = ~(1U << 0);
            uint32_t b1 = (GPIOC_IDR >> B1_PIN) & 1U;
            if ((last_b1 == 1U) && (b1 == 0U))
            {
                index = (index + 1U) % 3U;
                TIM2_CCR1 = duties[index];
            }
            last_b1 = b1;
        }
    }
}
