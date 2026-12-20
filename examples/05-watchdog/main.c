/*
 * Independent watchdog (IWDG): recover from a frozen program.
 *
 * Normal operation: LD2 (PA5) blinks slowly, and the main loop refreshes the watchdog
 * on every pass. Pressing B1 (PC13) simulates a bug: the program enters an endless
 * loop and stops refreshing. About one second later the watchdog resets the chip.
 *
 * After every reset, the program checks why it was reset. If it was the watchdog,
 * LD2 flashes quickly 10 times before normal operation starts again.
 *
 * Watchdog timeout (RM0390, section 20.3):
 *   t = 4 * 2^PR * (RLR + 1) / f_LSI = 32 * 1000 / 32 kHz = 1 s
 * The LSI is not accurate: 17 to 47 kHz (DS10693, Table 42), so 0.68 s to 1.9 s.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_CSR         (*(volatile uint32_t *)0x40023874U)  /* RCC + 0x74 clock control and status */

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_ODR       (*(volatile uint32_t *)0x40020014U)
#define GPIOC_MODER     (*(volatile uint32_t *)0x40020800U)
#define GPIOC_IDR       (*(volatile uint32_t *)0x40020810U)

/* IWDG: base 0x40003000 (RM0390, section 20.4) */
#define IWDG_KR         (*(volatile uint32_t *)0x40003000U)  /* + 0x00 key */
#define IWDG_PR         (*(volatile uint32_t *)0x40003004U)  /* + 0x04 prescaler */
#define IWDG_RLR        (*(volatile uint32_t *)0x40003008U)  /* + 0x08 reload value */
#define IWDG_SR         (*(volatile uint32_t *)0x4000300CU)  /* + 0x0C status */

/* Debug: keep the watchdog stopped while the debugger halts the CPU (RM0390, 33.16.4) */
#define DBGMCU_APB1_FZ  (*(volatile uint32_t *)0xE0042008U)

#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)

#define LD2_PIN         5U
#define B1_PIN          13U

#define KEY_START       0xCCCCU      /* start the watchdog */
#define KEY_REFRESH     0xAAAAU      /* reload the counter: "I'm still alive" */
#define KEY_UNLOCK      0x5555U      /* allow writes to PR and RLR */

volatile uint32_t started_by_watchdog;    /* 1 if this start was caused by the watchdog */

static void delay_ms(uint32_t ms)
{
    while (ms > 0U)
    {
        if ((SYST_CSR & (1U << 16)) != 0U)   /* COUNTFLAG: 1 ms has passed */
        {
            ms--;
        }
    }
}

static void watchdog_start(void)
{
    DBGMCU_APB1_FZ |= (1U << 12);       /* DBG_IWDG_STOP */

    IWDG_KR  = KEY_START;               /* starts the LSI and the watchdog: it can't be stopped again */
    IWDG_KR  = KEY_UNLOCK;
    IWDG_PR  = 3U;                      /* divider /32 */
    IWDG_RLR = 1000U - 1U;              /* 1000 counts of 1 ms = 1 s */
    while (IWDG_SR != 0U)               /* wait until both values are taken over */
    {
    }
    IWDG_KR  = KEY_REFRESH;
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 2);       /* GPIOAEN, GPIOCEN */
    GPIOA_MODER &= ~(3U << (LD2_PIN * 2U));
    GPIOA_MODER |=  (1U << (LD2_PIN * 2U));     /* PA5: output */
    GPIOC_MODER &= ~(3U << (B1_PIN * 2U));      /* PC13: input */

    SYST_RVR = 16000U - 1U;                     /* 1 ms at 16 MHz */
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 0);

    /* Why did we start? The reset flags stay set until RMVF clears them. */
    if ((RCC_CSR & (1U << 29)) != 0U)           /* IWDGRSTF */
    {
        started_by_watchdog = 1U;
        for (uint32_t i = 0U; i < 20U; i++)     /* 10 quick flashes */
        {
            GPIOA_ODR ^= (1U << LD2_PIN);
            delay_ms(50U);
        }
    }
    RCC_CSR |= (1U << 24);                      /* RMVF: clear all reset flags */

    watchdog_start();

    while (1)
    {
        GPIOA_ODR ^= (1U << LD2_PIN);
        delay_ms(250U);

        if (((GPIOC_IDR >> B1_PIN) & 1U) == 0U)
        {
            while (1)                           /* the simulated bug: stuck forever */
            {
            }
        }

        IWDG_KR = KEY_REFRESH;                  /* everything went well this pass */
    }
}
