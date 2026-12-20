/*
 * ADC: read a potentiometer on A0 (PA0, ADC1 channel 0) and show the value in two ways:
 *   - in the debugger: raw (0-4095) and millivolts
 *   - as the brightness of LD2 (PA5), with TIM2 PWM: CCR1 = raw
 *
 * Once per second, the program also measures the internal reference VREFINT
 * (ADC1 channel 17) and calculates the real analog supply voltage vdda_mv with
 * the factory calibration value VREFIN_CAL (DS10693, Table 84).
 *
 * Clocks: 16 MHz HSI, APB2 = 16 MHz, ADC clock = APB2 / 2 = 8 MHz (ADCPRE reset value).
 * 480 sampling cycles + 12 conversion cycles = 492 cycles = 61.5 us per conversion.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)
#define RCC_APB2ENR     (*(volatile uint32_t *)0x40023844U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)

/* ADC1: base 0x40012000 (RM0390, section 13.13) */
#define ADC1_SR         (*(volatile uint32_t *)0x40012000U)  /* + 0x00 status */
#define ADC1_CR2        (*(volatile uint32_t *)0x40012008U)  /* + 0x08 control 2 */
#define ADC1_SMPR1      (*(volatile uint32_t *)0x4001200CU)  /* + 0x0C sampling time, channels 10-18 */
#define ADC1_SMPR2      (*(volatile uint32_t *)0x40012010U)  /* + 0x10 sampling time, channels 0-9 */
#define ADC1_SQR3       (*(volatile uint32_t *)0x40012034U)  /* + 0x34 first channel of the sequence */
#define ADC1_DR         (*(volatile uint32_t *)0x4001204CU)  /* + 0x4C result */
#define ADC_CCR         (*(volatile uint32_t *)0x40012304U)  /* common registers: ADC1 base + 0x300 + 0x04 */

/* Factory calibration: VREFINT measured at 30 C with VDDA = 3.3 V */
#define VREFIN_CAL      (*(const volatile uint16_t *)0x1FFF7A2AU)

#define TIM2_CR1        (*(volatile uint32_t *)0x40000000U)
#define TIM2_EGR        (*(volatile uint32_t *)0x40000014U)
#define TIM2_CCMR1      (*(volatile uint32_t *)0x40000018U)
#define TIM2_CCER       (*(volatile uint32_t *)0x40000020U)
#define TIM2_PSC        (*(volatile uint32_t *)0x40000028U)
#define TIM2_ARR        (*(volatile uint32_t *)0x4000002CU)
#define TIM2_CCR1       (*(volatile uint32_t *)0x40000034U)

#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)

#define POT_PIN         0U           /* PA0 = A0 */
#define LD2_PIN         5U
#define CH_POT          0U
#define CH_VREFINT      17U

/* Watch these in the debugger */
volatile uint32_t raw;
volatile uint32_t millivolts;
volatile uint32_t vref_raw;
volatile uint32_t vdda_mv = 3300U;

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

static uint32_t adc_read(uint32_t channel)
{
    ADC1_SQR3 = channel;                       /* SQ1: the only channel in the sequence */
    ADC1_CR2 |= (1U << 30);                    /* SWSTART */
    while ((ADC1_SR & (1U << 1)) == 0U)        /* EOC: conversion complete */
    {
    }
    return ADC1_DR;                            /* reading DR also clears EOC */
}

static void adc_init(void)
{
    GPIOA_MODER |= (3U << (POT_PIN * 2U));     /* PA0: analog mode (11) */

    ADC_CCR |= (1U << 23);                     /* TSVREFE: switch on VREFINT */

    ADC1_SMPR2 |= (7U << (CH_POT * 3U));               /* channel 0: 480 cycles */
    ADC1_SMPR1 |= (7U << ((CH_VREFINT - 10U) * 3U));   /* channel 17: 480 cycles */

    ADC1_CR2 |= (1U << 0);                     /* ADON */
    delay_ms(1U);                              /* power-up time tSTAB: 3 us (DS10693, Table 74) */
}

static void pwm_init(void)
{
    GPIOA_MODER &= ~(3U << (LD2_PIN * 2U));
    GPIOA_MODER |=  (2U << (LD2_PIN * 2U));    /* alternate function */
    GPIOA_AFRL  &= ~(0xFU << (LD2_PIN * 4U));
    GPIOA_AFRL  |=  (1U   << (LD2_PIN * 4U));  /* AF1 = TIM2_CH1 */

    TIM2_PSC   = 0U;                           /* 16 MHz */
    TIM2_ARR   = 4096U - 1U;                   /* 4096 steps, like the ADC: 3.9 kHz */
    TIM2_CCMR1 |= (6U << 4) | (1U << 3);       /* PWM mode 1, OC1PE */
    TIM2_CCER  |= (1U << 0);                   /* CC1E */
    TIM2_CR1   = (1U << 7);                    /* ARPE */
    TIM2_EGR   = (1U << 0);                    /* UG */
    TIM2_CR1  |= (1U << 0);                    /* CEN */
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0);                  /* GPIOAEN */
    RCC_APB1ENR |= (1U << 0);                  /* TIM2EN */
    RCC_APB2ENR |= (1U << 8);                  /* ADC1EN */

    SYST_RVR = 16000U - 1U;                    /* 1 ms at 16 MHz */
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 0);

    adc_init();
    pwm_init();

    uint32_t count = 0U;

    while (1)
    {
        if ((count % 100U) == 0U)              /* once per second */
        {
            vref_raw = adc_read(CH_VREFINT);
            vdda_mv  = (3300U * VREFIN_CAL) / vref_raw;
        }

        raw        = adc_read(CH_POT);
        millivolts = (raw * vdda_mv) / 4095U;
        TIM2_CCR1  = raw;

        count++;
        delay_ms(10U);
    }
}
