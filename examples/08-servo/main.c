/*
 * Motors: a hobby servo follows a potentiometer.
 *
 *   - Servo signal on D12 (PA6, TIM3 channel 1): 50 Hz, pulse 1000-2000 us
 *   - Potentiometer on A0 (PA0, ADC1 channel 0), as in the ADC example
 *   - A small exponential moving average (see the Filtering lesson) keeps the
 *     servo from twitching when the reading is noisy.
 *
 * The servo needs its own 5 V supply. Only the signal wire and GND go to the Nucleo.
 *
 * Clocks: 16 MHz HSI, timer clock 16 MHz.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)
#define RCC_APB2ENR     (*(volatile uint32_t *)0x40023844U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)

#define ADC1_SR         (*(volatile uint32_t *)0x40012000U)
#define ADC1_CR2        (*(volatile uint32_t *)0x40012008U)
#define ADC1_SMPR2      (*(volatile uint32_t *)0x40012010U)
#define ADC1_SQR3       (*(volatile uint32_t *)0x40012034U)
#define ADC1_DR         (*(volatile uint32_t *)0x4001204CU)

/* TIM3: base 0x40000400 */
#define TIM3_CR1        (*(volatile uint32_t *)0x40000400U)
#define TIM3_EGR        (*(volatile uint32_t *)0x40000414U)
#define TIM3_CCMR1      (*(volatile uint32_t *)0x40000418U)
#define TIM3_CCER       (*(volatile uint32_t *)0x40000420U)
#define TIM3_PSC        (*(volatile uint32_t *)0x40000428U)
#define TIM3_ARR        (*(volatile uint32_t *)0x4000042CU)
#define TIM3_CCR1       (*(volatile uint32_t *)0x40000434U)

#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)

#define POT_PIN         0U                   /* PA0 = A0 */
#define SERVO_PIN       6U                   /* PA6 = D12 */

/* Many servos accept a wider range, often 500-2500 us. Widen it step by step:
   a servo that pushes against its end stop buzzes, draws a lot of current, and wears out. */
#define PULSE_MIN_US    1000U
#define PULSE_MAX_US    2000U

/* Watch these in the debugger */
volatile uint32_t raw;
volatile uint32_t smoothed;
volatile uint32_t pulse_us;
volatile uint32_t angle;                     /* 0-180 degrees, assuming the range above covers 180 */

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

static uint32_t adc_read(void)
{
    ADC1_CR2 |= (1U << 30);                  /* SWSTART */
    while ((ADC1_SR & (1U << 1)) == 0U)      /* EOC */
    {
    }
    return ADC1_DR;
}

static void adc_init(void)
{
    GPIOA_MODER |= (3U << (POT_PIN * 2U));   /* PA0: analog */
    ADC1_SMPR2  |= (7U << (POT_PIN * 3U));   /* channel 0: 480 cycles */
    ADC1_SQR3    = 0U;                       /* channel 0 */
    ADC1_CR2    |= (1U << 0);                /* ADON */
    delay_ms(1U);
}

static void servo_init(void)
{
    GPIOA_MODER &= ~(3U << (SERVO_PIN * 2U));
    GPIOA_MODER |=  (2U << (SERVO_PIN * 2U));        /* alternate function */
    GPIOA_AFRL  &= ~(0xFU << (SERVO_PIN * 4U));
    GPIOA_AFRL  |=  (2U   << (SERVO_PIN * 4U));      /* AF2 = TIM3_CH1 */

    TIM3_PSC   = 16U - 1U;                   /* 16 MHz / 16 = 1 MHz: one count = 1 us */
    TIM3_ARR   = 20000U - 1U;                /* 20 000 us = 20 ms period = 50 Hz */
    TIM3_CCR1  = 1500U;                      /* start in the middle */
    TIM3_CCMR1 |= (6U << 4) | (1U << 3);     /* PWM mode 1, OC1PE */
    TIM3_CCER  |= (1U << 0);                 /* CC1E */
    TIM3_CR1   = (1U << 7);                  /* ARPE */
    TIM3_EGR   = (1U << 0);                  /* UG */
    TIM3_CR1  |= (1U << 0);                  /* CEN */
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0);                /* GPIOAEN */
    RCC_APB1ENR |= (1U << 1);                /* TIM3EN */
    RCC_APB2ENR |= (1U << 8);                /* ADC1EN */

    SYST_RVR = 16000U - 1U;                  /* 1 ms at 16 MHz */
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 0);

    adc_init();
    servo_init();

    uint32_t ema_scaled = adc_read() << 3;   /* start the filter at the first reading */

    while (1)
    {
        raw        = adc_read();
        ema_scaled = ema_scaled + raw - (ema_scaled >> 3);    /* alpha = 1/8 */
        smoothed   = ema_scaled >> 3;

        /* 0-4095 -> PULSE_MIN_US-PULSE_MAX_US */
        pulse_us  = PULSE_MIN_US + (smoothed * (PULSE_MAX_US - PULSE_MIN_US)) / 4095U;
        angle     = ((pulse_us - PULSE_MIN_US) * 180U) / (PULSE_MAX_US - PULSE_MIN_US);
        TIM3_CCR1 = pulse_us;                /* takes effect at the next period, thanks to OC1PE */

        delay_ms(10U);
    }
}
