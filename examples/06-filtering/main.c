/*
 * Filtering: the potentiometer on A0 (PA0) is sampled once per millisecond, and the
 * reading goes through two software filters:
 *
 *   average    moving average of the last 16 samples
 *   smoothed   exponential filter: smoothed += (raw - smoothed) / 8
 *
 * To show how much each filter helps, the program measures the noise: for every
 * 1000 samples (1 s), it records the difference between the highest and the lowest
 * value (peak-to-peak) of each signal. Keep the potentiometer still and compare
 *   raw_pp, average_pp, smoothed_pp
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB2ENR     (*(volatile uint32_t *)0x40023844U)
#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)

#define ADC1_SR         (*(volatile uint32_t *)0x40012000U)
#define ADC1_CR2        (*(volatile uint32_t *)0x40012008U)
#define ADC1_SMPR2      (*(volatile uint32_t *)0x40012010U)
#define ADC1_SQR3       (*(volatile uint32_t *)0x40012034U)
#define ADC1_DR         (*(volatile uint32_t *)0x4001204CU)

#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)

#define POT_PIN         0U
#define AVG_N           16U          /* power of 2: the division becomes a shift */
#define EMA_SHIFT       3U           /* alpha = 1 / 2^3 = 1/8 */

/* Current values */
volatile uint32_t raw;
volatile uint32_t average;
volatile uint32_t smoothed;

/* Noise of the last second, peak-to-peak */
volatile uint32_t raw_pp;
volatile uint32_t average_pp;
volatile uint32_t smoothed_pp;

typedef struct
{
    uint32_t min;
    uint32_t max;
} range_t;

static void range_reset(range_t *r)
{
    r->min = 0xFFFFFFFFU;
    r->max = 0U;
}

static void range_add(range_t *r, uint32_t value)
{
    if (value < r->min) { r->min = value; }
    if (value > r->max) { r->max = value; }
}

static uint32_t adc_read(void)
{
    ADC1_CR2 |= (1U << 30);                    /* SWSTART */
    while ((ADC1_SR & (1U << 1)) == 0U)        /* EOC */
    {
    }
    return ADC1_DR;
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0);                  /* GPIOAEN */
    RCC_APB2ENR |= (1U << 8);                  /* ADC1EN */
    GPIOA_MODER |= (3U << (POT_PIN * 2U));     /* PA0: analog */

    ADC1_SMPR2 |= (7U << (POT_PIN * 3U));      /* 480 cycles */
    ADC1_SQR3   = 0U;                          /* channel 0 */
    ADC1_CR2   |= (1U << 0);                   /* ADON */

    SYST_RVR = 16000U - 1U;                    /* 1 ms at 16 MHz */
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 0);

    /* Start every filter at the first reading, so they don't climb up from 0 */
    uint32_t first = adc_read();
    uint32_t window[AVG_N];
    uint32_t sum = 0U;
    for (uint32_t i = 0U; i < AVG_N; i++)
    {
        window[i] = first;
        sum += first;
    }
    uint32_t next = 0U;
    uint32_t ema_scaled = first << EMA_SHIFT;  /* 8 x smoothed: keeps 3 bits after the point */

    range_t r_raw, r_avg, r_ema;
    range_reset(&r_raw);
    range_reset(&r_avg);
    range_reset(&r_ema);
    uint32_t samples = 0U;

    while (1)
    {
        if ((SYST_CSR & (1U << 16)) == 0U)     /* wait for the next 1 ms tick */
        {
            continue;
        }

        raw = adc_read();

        /* Moving average: replace the oldest sample in the window, keep a running sum */
        sum = sum - window[next] + raw;
        window[next] = raw;
        next = (next + 1U) % AVG_N;
        average = sum / AVG_N;

        /* Exponential filter, in integers: ema += raw - ema / 8 */
        ema_scaled = ema_scaled + raw - (ema_scaled >> EMA_SHIFT);
        smoothed = ema_scaled >> EMA_SHIFT;

        range_add(&r_raw, raw);
        range_add(&r_avg, average);
        range_add(&r_ema, smoothed);

        if (++samples >= 1000U)
        {
            raw_pp      = r_raw.max - r_raw.min;
            average_pp  = r_avg.max - r_avg.min;
            smoothed_pp = r_ema.max - r_ema.min;
            range_reset(&r_raw);
            range_reset(&r_avg);
            range_reset(&r_ema);
            samples = 0U;
        }
    }
}
