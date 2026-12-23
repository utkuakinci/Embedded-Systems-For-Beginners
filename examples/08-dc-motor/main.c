/*
 * Motors: control a DC motor's speed and direction with a TB6612FNG motor driver.
 *
 *   - Potentiometer on A0: middle = stop, one side = forward, other side = backward
 *   - PWMA on D12 (PA6, TIM3 channel 1): 20 kHz PWM sets the speed
 *   - AIN1 on D7 (PA8), AIN2 on D8 (PA9) set the direction
 *   - Hold B1: short brake
 *
 * The speed changes by at most RAMP_STEP every 10 ms. Starting or reversing a
 * motor instantly draws a large current spike; ramping keeps it smaller.
 *
 * TB6612FNG truth table (datasheet, "H-SW Control Function"), with STBY high:
 *   IN1 IN2 PWM   OUT1 OUT2  mode
 *    H   L   H     H    L    CW (forward)
 *    L   H   H     L    H    CCW (backward)
 *    H   H   x     L    L    short brake
 *  H L / L H L     L    L    short brake (during the PWM low time)
 *    L   L   H    off  off   stop: the motor coasts
 *
 * Clocks: 16 MHz HSI, timer clock 16 MHz.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)
#define RCC_APB2ENR     (*(volatile uint32_t *)0x40023844U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)
#define GPIOA_BSRR      (*(volatile uint32_t *)0x40020018U)
#define GPIOC_IDR       (*(volatile uint32_t *)0x40020810U)

#define ADC1_SR         (*(volatile uint32_t *)0x40012000U)
#define ADC1_CR2        (*(volatile uint32_t *)0x40012008U)
#define ADC1_SMPR2      (*(volatile uint32_t *)0x40012010U)
#define ADC1_SQR3       (*(volatile uint32_t *)0x40012034U)
#define ADC1_DR         (*(volatile uint32_t *)0x4001204CU)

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
#define PWM_PIN         6U                   /* PA6 = D12 -> PWMA */
#define IN1_PIN         8U                   /* PA8 = D7  -> AIN1 */
#define IN2_PIN         9U                   /* PA9 = D8  -> AIN2 */
#define B1_PIN          13U                  /* PC13 */

#define PWM_TOP         800                  /* 16 MHz / 800 = 20 kHz, above what we can hear */
#define DEAD_ZONE       200                  /* ADC counts around the middle that mean "stop" */
#define RAMP_STEP       16                   /* PWM counts per 10 ms: 0 to full speed in 0.5 s */

/* Watch these in the debugger */
volatile int32_t target;                     /* -800 (full backward) to +800 (full forward) */
volatile int32_t speed;                      /* the value actually applied, after ramping */
volatile uint32_t braking;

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

static void pin_set(uint32_t pin, uint32_t high)
{
    GPIOA_BSRR = (high != 0U) ? (1U << pin) : (1U << (pin + 16U));
}

/* Applies a speed from -PWM_TOP to +PWM_TOP, or the short brake */
static void motor_apply(int32_t value, uint32_t brake)
{
    if (brake != 0U)
    {
        pin_set(IN1_PIN, 1U);                /* H H: short brake */
        pin_set(IN2_PIN, 1U);
        TIM3_CCR1 = 0U;
    }
    else if (value > 0)
    {
        pin_set(IN2_PIN, 0U);                /* H L: forward */
        pin_set(IN1_PIN, 1U);
        TIM3_CCR1 = (uint32_t)value;
    }
    else if (value < 0)
    {
        pin_set(IN1_PIN, 0U);                /* L H: backward */
        pin_set(IN2_PIN, 1U);
        TIM3_CCR1 = (uint32_t)(-value);
    }
    else
    {
        pin_set(IN1_PIN, 0U);                /* L L: outputs off, the motor coasts */
        pin_set(IN2_PIN, 0U);
        TIM3_CCR1 = 0U;
    }
}

static void hardware_init(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 2);    /* GPIOAEN, GPIOCEN */
    RCC_APB1ENR |= (1U << 1);                /* TIM3EN */
    RCC_APB2ENR |= (1U << 8);                /* ADC1EN */

    SYST_RVR = 16000U - 1U;                  /* 1 ms at 16 MHz */
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 0);

    /* Direction pins: outputs, start low (stop) */
    GPIOA_BSRR   = (1U << (IN1_PIN + 16U)) | (1U << (IN2_PIN + 16U));
    GPIOA_MODER &= ~((3U << (IN1_PIN * 2U)) | (3U << (IN2_PIN * 2U)));
    GPIOA_MODER |=  (1U << (IN1_PIN * 2U)) | (1U << (IN2_PIN * 2U));

    /* ADC on A0 */
    GPIOA_MODER |= (3U << (POT_PIN * 2U));
    ADC1_SMPR2  |= (7U << (POT_PIN * 3U));
    ADC1_SQR3    = 0U;
    ADC1_CR2    |= (1U << 0);                /* ADON */
    delay_ms(1U);

    /* TIM3 channel 1 on PA6: 20 kHz PWM, duty 0 */
    GPIOA_MODER &= ~(3U << (PWM_PIN * 2U));
    GPIOA_MODER |=  (2U << (PWM_PIN * 2U));
    GPIOA_AFRL  &= ~(0xFU << (PWM_PIN * 4U));
    GPIOA_AFRL  |=  (2U   << (PWM_PIN * 4U));        /* AF2 = TIM3_CH1 */
    TIM3_PSC   = 0U;
    TIM3_ARR   = (uint32_t)PWM_TOP - 1U;
    TIM3_CCR1  = 0U;
    TIM3_CCMR1 |= (6U << 4) | (1U << 3);     /* PWM mode 1, OC1PE */
    TIM3_CCER  |= (1U << 0);                 /* CC1E */
    TIM3_CR1   = (1U << 7);                  /* ARPE */
    TIM3_EGR   = (1U << 0);                  /* UG */
    TIM3_CR1  |= (1U << 0);                  /* CEN */
}

int main(void)
{
    hardware_init();

    while (1)
    {
        /* Potentiometer -> target speed with a dead zone in the middle */
        int32_t centered = (int32_t)adc_read() - 2048;
        if (centered > DEAD_ZONE)
        {
            target = ((centered - DEAD_ZONE) * PWM_TOP) / (2047 - DEAD_ZONE);
        }
        else if (centered < -DEAD_ZONE)
        {
            target = ((centered + DEAD_ZONE) * PWM_TOP) / (2048 - DEAD_ZONE);
        }
        else
        {
            target = 0;
        }

        braking = ((GPIOC_IDR & (1U << B1_PIN)) == 0U) ? 1U : 0U;   /* B1 pulls PC13 low */

        if (braking != 0U)
        {
            speed = 0;                       /* after the brake, start again from 0 */
        }
        else if (speed < target)             /* ramp towards the target */
        {
            speed = ((target - speed) > RAMP_STEP) ? (speed + RAMP_STEP) : target;
        }
        else if (speed > target)
        {
            speed = ((speed - target) > RAMP_STEP) ? (speed - RAMP_STEP) : target;
        }

        motor_apply(speed, braking);
        delay_ms(10U);
    }
}
