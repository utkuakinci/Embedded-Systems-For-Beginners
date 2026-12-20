/*
 * DAC: generate a slow sine wave on A2 (PA4, DAC channel 1).
 *
 * TIM6 interrupts 1000 times per second. Every 20 interrupts, the handler writes the
 * next of 50 table values to the DAC: 50 x 20 ms = 1 s, so the sine has 1 Hz.
 * While B1 (PC13) is held, it moves on every 2 interrupts instead: 10 Hz.
 *
 * Loopback: connect A2 to A0 (PA0) with a jumper wire. The main loop measures the
 * DAC output with ADC1 channel 0, so dac_value and adc_value can be compared in the
 * debugger. They should be within a few counts of each other.
 *
 * The table stays between 252 and 3844 (about 0.2 V to 3.1 V), the output range of
 * the DAC with its buffer on (DS10693, Table 85).
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)
#define RCC_APB2ENR     (*(volatile uint32_t *)0x40023844U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOC_MODER     (*(volatile uint32_t *)0x40020800U)
#define GPIOC_IDR       (*(volatile uint32_t *)0x40020810U)

/* DAC: base 0x40007400 (RM0390, section 14.5) */
#define DAC_CR          (*(volatile uint32_t *)0x40007400U)  /* + 0x00 control */
#define DAC_DHR12R1     (*(volatile uint32_t *)0x40007408U)  /* + 0x08 channel 1, 12-bit right-aligned */

/* TIM6: basic timer, base 0x40001000 (RM0390, section 19.4) */
#define TIM6_CR1        (*(volatile uint32_t *)0x40001000U)
#define TIM6_DIER       (*(volatile uint32_t *)0x4000100CU)
#define TIM6_SR         (*(volatile uint32_t *)0x40001010U)
#define TIM6_EGR        (*(volatile uint32_t *)0x40001014U)
#define TIM6_PSC        (*(volatile uint32_t *)0x40001028U)
#define TIM6_ARR        (*(volatile uint32_t *)0x4000102CU)

#define ADC1_SR         (*(volatile uint32_t *)0x40012000U)
#define ADC1_CR2        (*(volatile uint32_t *)0x40012008U)
#define ADC1_SMPR2      (*(volatile uint32_t *)0x40012010U)
#define ADC1_SQR3       (*(volatile uint32_t *)0x40012034U)
#define ADC1_DR         (*(volatile uint32_t *)0x4001204CU)

#define NVIC_ISER1      (*(volatile uint32_t *)0xE000E104U)  /* interrupts 32-63 */
#define NVIC_IPR_BYTE(n) (*(volatile uint8_t *)(0xE000E400U + (n)))

#define TIM6_DAC_IRQn   54U
#define DAC_PIN         4U           /* PA4 = A2 */
#define ADC_PIN         0U           /* PA0 = A0 */
#define B1_PIN          13U
#define SLOW_DIVIDER    20U          /* 1 Hz */
#define FAST_DIVIDER    2U           /* 10 Hz */

static const uint16_t sine[50] =
{
    2048, 2274, 2496, 2711, 2915, 3106, 3280, 3435, 3568, 3677,
    3760, 3816, 3844, 3844, 3816, 3760, 3677, 3568, 3435, 3280,
    3106, 2915, 2711, 2496, 2274, 2048, 1822, 1600, 1385, 1181,
     990,  816,  661,  528,  419,  336,  280,  252,  252,  280,
     336,  419,  528,  661,  816,  990, 1181, 1385, 1600, 1822,
};

volatile uint32_t divider = SLOW_DIVIDER;
volatile uint32_t dac_value;         /* last value written to the DAC */
volatile uint32_t adc_value;         /* the same voltage, measured on A0 */

/* Shared by TIM6 and the DAC underrun interrupt: check the TIM6 flag */
void TIM6_DAC_IRQHandler(void)
{
    static uint32_t ticks;
    static uint32_t index;

    if ((TIM6_SR & (1U << 0)) != 0U)          /* UIF */
    {
        TIM6_SR = ~(1U << 0);
        if (++ticks >= divider)
        {
            ticks = 0U;
            index = (index + 1U) % 50U;
            dac_value   = sine[index];
            DAC_DHR12R1 = dac_value;           /* the output follows within a few microseconds */
        }
    }
}

static uint32_t adc_read(uint32_t channel)
{
    ADC1_SQR3 = channel;
    ADC1_CR2 |= (1U << 30);                    /* SWSTART */
    while ((ADC1_SR & (1U << 1)) == 0U)        /* EOC */
    {
    }
    return ADC1_DR;
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 2);      /* GPIOAEN, GPIOCEN */
    RCC_APB1ENR |= (1U << 29) | (1U << 4);     /* DACEN, TIM6EN */
    RCC_APB2ENR |= (1U << 8);                  /* ADC1EN */

    /* PA4 and PA0: analog mode (11). For the DAC pin, this avoids extra current (RM0390, 14.2). */
    GPIOA_MODER |= (3U << (DAC_PIN * 2U)) | (3U << (ADC_PIN * 2U));
    GPIOC_MODER &= ~(3U << (B1_PIN * 2U));

    /* DAC channel 1: enabled, output buffer on (BOFF1 = 0), no trigger (TEN1 = 0):
       a value written to DHR12R1 goes to the output one APB1 clock cycle later. */
    DAC_DHR12R1 = sine[0];
    DAC_CR |= (1U << 0);                       /* EN1 */

    ADC1_SMPR2 |= (7U << (ADC_PIN * 3U));      /* channel 0: 480 cycles */
    ADC1_CR2   |= (1U << 0);                   /* ADON */

    /* TIM6: 1 kHz update interrupt */
    TIM6_PSC  = 16U - 1U;                      /* 1 MHz */
    TIM6_ARR  = 1000U - 1U;                    /* 1 ms */
    TIM6_EGR  = (1U << 0);
    TIM6_SR   = 0U;
    TIM6_DIER = (1U << 0);                     /* UIE */
    NVIC_IPR_BYTE(TIM6_DAC_IRQn) = (uint8_t)(5U << 4);
    NVIC_ISER1 = (1U << (TIM6_DAC_IRQn - 32U));
    TIM6_CR1  = (1U << 0);                     /* CEN */

    while (1)
    {
        uint32_t pressed = ((GPIOC_IDR >> B1_PIN) & 1U) == 0U;
        divider   = pressed ? FAST_DIVIDER : SLOW_DIVIDER;
        adc_value = adc_read(ADC_PIN);
    }
}
