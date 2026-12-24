/*
 * Project 3: motor control with safety features.
 *
 * A potentiometer sets the speed and direction of a DC motor through a
 * TB6612FNG driver, as in the module 08 example. This project adds what a real
 * motor controller needs before anyone trusts it:
 *
 *   - Filtering:       the potentiometer reading is smoothed (module 06).
 *   - Ramping:         the speed changes gradually, never in one jump.
 *   - Start interlock: after power-up, the motor only starts once the knob has
 *                      been turned to the middle (stop) position. A motor must
 *                      never start by itself just because the knob was left at
 *                      full speed.
 *   - Emergency stop:  B1 brakes the motor, then puts the driver in standby.
 *                      The stop stays active after B1 is released, until the
 *                      knob is back in the middle.
 *   - Watchdog:        if the program hangs, the IWDG resets the chip. After a
 *                      reset all pins are inputs, and the driver's internal
 *                      pull-downs put it in standby: the motor stops.
 *
 *   Potentiometer  A0  (PA0)
 *   PWMA           D12 (PA6, TIM3 channel 1, 20 kHz)
 *   AIN1           D7  (PA8)
 *   AIN2           D8  (PA9)
 *   STBY           D4  (PB5)   high = driver on, low = standby
 *   Emergency stop B1  (PC13)
 *   Status         LD2 (PA5)   slow blink = waiting, on = running, fast blink = stopped
 *
 * A status line goes to the serial terminal 4 times per second, with the UART
 * driver from the module 08 example (see the Makefile).
 *
 * Pins: UM1724, Table 19. Clocks: 16 MHz HSI.
 */

#include <stdint.h>
#include "uart.h"

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)
#define RCC_APB2ENR     (*(volatile uint32_t *)0x40023844U)
#define RCC_CSR         (*(volatile uint32_t *)0x40023874U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)
#define GPIOA_BSRR      (*(volatile uint32_t *)0x40020018U)
#define GPIOB_MODER     (*(volatile uint32_t *)0x40020400U)
#define GPIOB_BSRR      (*(volatile uint32_t *)0x40020418U)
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

#define IWDG_KR         (*(volatile uint32_t *)0x40003000U)
#define IWDG_PR         (*(volatile uint32_t *)0x40003004U)
#define IWDG_RLR        (*(volatile uint32_t *)0x40003008U)
#define IWDG_SR         (*(volatile uint32_t *)0x4000300CU)
#define DBGMCU_APB1_FZ  (*(volatile uint32_t *)0xE0042008U)

#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)

#define LD2_PIN         5U                   /* PA5 */
#define PWM_PIN         6U                   /* PA6 */
#define IN1_PIN         8U                   /* PA8 */
#define IN2_PIN         9U                   /* PA9 */
#define STBY_PIN        5U                   /* PB5 */
#define B1_PIN          13U                  /* PC13 */

#define PWM_TOP         800                  /* 16 MHz / 800 = 20 kHz */
#define DEAD_ZONE       200                  /* ADC counts around the middle that mean "stop" */
#define RAMP_STEP       16                   /* PWM counts per 10 ms: 0 to full speed in 0.5 s */
#define EMA_SHIFT       3U                   /* filter: alpha = 1/8 per 10 ms step */
#define CONTROL_MS      10U                  /* the control loop runs every 10 ms */
#define REPORT_MS       250U
#define BRAKE_MS        500U                 /* short brake, then standby */
#define RELEASE_MS      50U                  /* B1 must be released this long: contact bounce */

#define KEY_START       0xCCCCU
#define KEY_REFRESH     0xAAAAU
#define KEY_UNLOCK      0x5555U

typedef enum
{
    WAIT_FOR_ZERO = 0,                       /* motor off until the knob is in the middle */
    RUNNING,
    EMERGENCY_STOP
} state_t;

/* Watch these in the debugger */
volatile uint32_t ms_ticks;
volatile state_t state;
volatile uint32_t pot_raw;                   /* 0..4095, unfiltered */
volatile uint32_t pot_filtered;
volatile int32_t target;                     /* -800 (full backward) to +800 (full forward) */
volatile int32_t speed;                      /* the value actually applied */
volatile uint32_t watchdog_resets;           /* 1 if the last reset came from the watchdog */
volatile uint32_t simulate_hang;             /* set to 1 in the debugger to test the watchdog */

static uint32_t state_started;
static uint32_t ema_scaled;                  /* 8 x the filtered value, keeps 3 bits after the point */

void SysTick_Handler(void)
{
    ms_ticks++;
}

/* ---- Hardware ---- */

static uint32_t adc_read(void)
{
    ADC1_CR2 |= (1U << 30);                  /* SWSTART */
    while ((ADC1_SR & (1U << 1)) == 0U)      /* EOC */
    {
    }
    return ADC1_DR;
}

static void pin_a(uint32_t pin, uint32_t high)
{
    GPIOA_BSRR = (high != 0U) ? (1U << pin) : (1U << (pin + 16U));
}

static void driver_enable(uint32_t on)
{
    GPIOB_BSRR = (on != 0U) ? (1U << STBY_PIN) : (1U << (STBY_PIN + 16U));
}

/* Applies a speed from -PWM_TOP to +PWM_TOP. The pin that goes low is always
   changed first, so the outputs pass through "stop", never through "brake". */
static void motor_drive(int32_t value)
{
    if (value > 0)
    {
        pin_a(IN2_PIN, 0U);                  /* H L: forward */
        pin_a(IN1_PIN, 1U);
        TIM3_CCR1 = (uint32_t)value;
    }
    else if (value < 0)
    {
        pin_a(IN1_PIN, 0U);                  /* L H: backward */
        pin_a(IN2_PIN, 1U);
        TIM3_CCR1 = (uint32_t)(-value);
    }
    else
    {
        pin_a(IN1_PIN, 0U);                  /* L L: outputs off, the motor coasts */
        pin_a(IN2_PIN, 0U);
        TIM3_CCR1 = 0U;
    }
}

static void motor_brake(void)
{
    TIM3_CCR1 = 0U;
    pin_a(IN1_PIN, 1U);                      /* H H: short brake */
    pin_a(IN2_PIN, 1U);
}

static void watchdog_start(void)
{
    DBGMCU_APB1_FZ |= (1U << 12);            /* DBG_IWDG_STOP: no resets while the debugger halts */
    IWDG_KR  = KEY_START;
    IWDG_KR  = KEY_UNLOCK;
    IWDG_PR  = 0U;                           /* divider /4 */
    IWDG_RLR = 800U - 1U;                    /* 4 x 800 / 32 kHz = 100 ms (68 to 188 ms with the LSI's spread) */
    while (IWDG_SR != 0U)
    {
    }
    IWDG_KR  = KEY_REFRESH;
}

static void hardware_init(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 1) | (1U << 2);   /* GPIOAEN, GPIOBEN, GPIOCEN */
    RCC_APB1ENR |= (1U << 1);                           /* TIM3EN */
    RCC_APB2ENR |= (1U << 8);                           /* ADC1EN */

    /* Outputs, all low first: driver in standby, motor stopped */
    GPIOB_BSRR   = (1U << (STBY_PIN + 16U));
    GPIOB_MODER &= ~(3U << (STBY_PIN * 2U));
    GPIOB_MODER |=  (1U << (STBY_PIN * 2U));
    GPIOA_BSRR   = (1U << (IN1_PIN + 16U)) | (1U << (IN2_PIN + 16U)) | (1U << (LD2_PIN + 16U));
    GPIOA_MODER &= ~((3U << (IN1_PIN * 2U)) | (3U << (IN2_PIN * 2U)) | (3U << (LD2_PIN * 2U)));
    GPIOA_MODER |=  (1U << (IN1_PIN * 2U)) | (1U << (IN2_PIN * 2U)) | (1U << (LD2_PIN * 2U));

    /* ADC on A0: analog mode, longest sampling time */
    GPIOA_MODER |= (3U << 0);
    ADC1_SMPR2  |= (7U << 0);
    ADC1_SQR3    = 0U;
    ADC1_CR2    |= (1U << 0);                /* ADON */

    /* TIM3 channel 1 on PA6: 20 kHz PWM, duty 0 */
    GPIOA_MODER &= ~(3U << (PWM_PIN * 2U));
    GPIOA_MODER |=  (2U << (PWM_PIN * 2U));
    GPIOA_AFRL  &= ~(0xFU << (PWM_PIN * 4U));
    GPIOA_AFRL  |=  (2U   << (PWM_PIN * 4U));    /* AF2 = TIM3_CH1 */
    TIM3_PSC   = 0U;
    TIM3_ARR   = (uint32_t)PWM_TOP - 1U;
    TIM3_CCR1  = 0U;
    TIM3_CCMR1 |= (6U << 4) | (1U << 3);     /* PWM mode 1, OC1PE */
    TIM3_CCER  |= (1U << 0);                 /* CC1E */
    TIM3_CR1   = (1U << 7);                  /* ARPE */
    TIM3_EGR   = (1U << 0);                  /* UG */
    TIM3_CR1  |= (1U << 0);                  /* CEN */

    SYST_RVR = 16000U - 1U;                  /* 1 ms interrupt */
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 1) | (1U << 0);
}

/* ---- Control ---- */

/* Filtered potentiometer -> target speed, with a dead zone in the middle */
static int32_t knob_to_target(uint32_t pot)
{
    int32_t centered = (int32_t)pot - 2048;

    if (centered > DEAD_ZONE)
    {
        return ((centered - DEAD_ZONE) * PWM_TOP) / (2047 - DEAD_ZONE);
    }
    if (centered < -DEAD_ZONE)
    {
        return ((centered + DEAD_ZONE) * PWM_TOP) / (2048 - DEAD_ZONE);
    }
    return 0;
}

static void enter_state(state_t next)
{
    state = next;
    state_started = ms_ticks;
    speed = 0;

    switch (next)
    {
    case WAIT_FOR_ZERO:
        motor_drive(0);
        driver_enable(1U);
        uart_puts("waiting: turn the knob to the middle to start\r\n");
        break;
    case RUNNING:
        uart_puts("running\r\n");
        break;
    case EMERGENCY_STOP:
        motor_brake();
        uart_puts("EMERGENCY STOP: release B1, then turn the knob to the middle\r\n");
        break;
    default:
        break;
    }
}

static void control_step(void)
{
    uint32_t b1_pressed = ((GPIOC_IDR & (1U << B1_PIN)) == 0U) ? 1U : 0U;
    uint32_t elapsed = ms_ticks - state_started;
    static uint32_t b1_released_since;

    pot_raw = adc_read();
    ema_scaled = ema_scaled + pot_raw - (ema_scaled >> EMA_SHIFT);   /* module 06: exponential filter */
    pot_filtered = ema_scaled >> EMA_SHIFT;
    target = knob_to_target(pot_filtered);

    /* The emergency stop wins over everything, at once: no debouncing on the press */
    if ((b1_pressed != 0U) && (state != EMERGENCY_STOP))
    {
        enter_state(EMERGENCY_STOP);
        return;
    }

    switch (state)
    {
    case WAIT_FOR_ZERO:
        if (target == 0)
        {
            enter_state(RUNNING);
        }
        break;

    case RUNNING:
        if (speed < target)                  /* ramp towards the target */
        {
            speed = ((target - speed) > RAMP_STEP) ? (speed + RAMP_STEP) : target;
        }
        else if (speed > target)
        {
            speed = ((speed - target) > RAMP_STEP) ? (speed - RAMP_STEP) : target;
        }
        motor_drive(speed);
        break;

    case EMERGENCY_STOP:
        if (elapsed >= BRAKE_MS)
        {
            driver_enable(0U);               /* motor stopped: standby, outputs off */
        }
        if (b1_pressed != 0U)
        {
            b1_released_since = ms_ticks;
        }
        else if (((ms_ticks - b1_released_since) >= RELEASE_MS) && (elapsed >= BRAKE_MS))
        {
            enter_state(WAIT_FOR_ZERO);      /* still no motion: the knob must go to the middle first */
        }
        break;

    default:
        enter_state(EMERGENCY_STOP);         /* unknown state: stop */
        break;
    }
}

static void update_led(void)
{
    uint32_t on;

    switch (state)
    {
    case RUNNING:        on = 1U;                           break;
    case WAIT_FOR_ZERO:  on = ((ms_ticks / 500U) % 2U);     break;   /* 1 Hz */
    default:             on = ((ms_ticks / 100U) % 2U);     break;   /* 5 Hz */
    }
    pin_a(LD2_PIN, on);
}

static void print_signed(int32_t value)
{
    if (value < 0)
    {
        uart_putc('-');
        value = -value;
    }
    uart_put_uint((uint32_t)value);
}

static void report(void)
{
    static const char *const names[] = { "WAIT", "RUN ", "STOP" };

    uart_puts(names[state]);
    uart_puts("  pot ");
    uart_put_uint(pot_filtered);
    uart_puts("  target ");
    print_signed(target);
    uart_puts("  speed ");
    print_signed(speed);
    uart_puts("\r\n");
}

int main(void)
{
    hardware_init();
    uart_init();

    uart_puts("\r\nMotor control\r\n");
    if ((RCC_CSR & (1U << 29)) != 0U)        /* IWDGRSTF */
    {
        watchdog_resets = 1U;
        uart_puts("restarted by the watchdog\r\n");
    }
    RCC_CSR |= (1U << 24);                   /* RMVF: clear the reset flags */

    /* The ADC needs a moment after ADON before the first conversion, as in the module 08 example */
    uint32_t start = ms_ticks;
    while ((ms_ticks - start) < 2U)
    {
    }

    /* Start the filter at the first reading instead of 0, so it doesn't need time to settle */
    ema_scaled = adc_read() << EMA_SHIFT;

    watchdog_start();
    enter_state(WAIT_FOR_ZERO);

    uint32_t next_control = ms_ticks;
    uint32_t next_report = ms_ticks;

    while (1)
    {
        if ((int32_t)(ms_ticks - next_control) >= 0)
        {
            next_control += CONTROL_MS;
            control_step();
            update_led();
        }
        if ((int32_t)(ms_ticks - next_report) >= 0)
        {
            next_report += REPORT_MS;
            report();
        }

        while (simulate_hang != 0U)          /* the simulated bug: no more refreshes */
        {
        }
        IWDG_KR = KEY_REFRESH;
    }
}
