/*
 * Debouncing the user button B1 (PC13).
 *
 * Two counters, both visible in the debugger (CubeIDE: Live Expressions):
 *   raw_presses       counts every high-to-low change seen by fast polling, bounces included
 *   debounced_presses counts a press only after the level has been stable for 20 ms
 * Every debounced press also toggles the LED LD2 (PA5).
 *
 * Time base: SysTick, counting the 16 MHz HSI clock, wraps every 1 ms. It is polled
 * through its COUNTFLAG bit, so no interrupt is used.
 */

#include <stdint.h>

#define RCC_AHB1ENR   (*(volatile uint32_t *)0x40023830U)
#define GPIOA_MODER   (*(volatile uint32_t *)0x40020000U)
#define GPIOA_ODR     (*(volatile uint32_t *)0x40020014U)
#define GPIOC_MODER   (*(volatile uint32_t *)0x40020800U)
#define GPIOC_IDR     (*(volatile uint32_t *)0x40020810U)

/* SysTick: part of the Cortex-M4 core, not of the STM32 peripherals */
#define SYST_CSR      (*(volatile uint32_t *)0xE000E010U)  /* control and status */
#define SYST_RVR      (*(volatile uint32_t *)0xE000E014U)  /* reload value */
#define SYST_CVR      (*(volatile uint32_t *)0xE000E018U)  /* current value */

#define LD2_PIN       5U
#define B1_PIN        13U
#define DEBOUNCE_MS   20U

volatile uint32_t raw_presses;
volatile uint32_t debounced_presses;

static uint32_t button_level(void)
{
    return (GPIOC_IDR >> B1_PIN) & 1U;          /* 1 = released, 0 = pressed */
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 2);      /* GPIOAEN, GPIOCEN */
    GPIOA_MODER &= ~(3U << (LD2_PIN * 2U));
    GPIOA_MODER |=  (1U << (LD2_PIN * 2U));    /* PA5: output */
    GPIOC_MODER &= ~(3U << (B1_PIN * 2U));     /* PC13: input */

    SYST_RVR = 16000U - 1U;                    /* 16 000 clock cycles = 1 ms at 16 MHz */
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 0);          /* CLKSOURCE = CPU clock, ENABLE */

    uint32_t last_raw   = button_level();
    uint32_t last_ms    = last_raw;            /* level at the previous 1 ms sample */
    uint32_t debounced  = last_raw;            /* the accepted, stable level */
    uint32_t stable_ms  = 0U;

    while (1)
    {
        /* Without debouncing: look as often as possible */
        uint32_t raw = button_level();
        if ((last_raw == 1U) && (raw == 0U))
        {
            raw_presses++;
        }
        last_raw = raw;

        /* With debouncing: once per millisecond */
        if ((SYST_CSR & (1U << 16)) != 0U)     /* COUNTFLAG: 1 ms has passed (cleared by reading) */
        {
            if (raw == last_ms)
            {
                if (stable_ms < DEBOUNCE_MS)
                {
                    stable_ms++;
                }
            }
            else
            {
                stable_ms = 0U;                /* it moved: start counting again */
            }
            last_ms = raw;

            if ((stable_ms >= DEBOUNCE_MS) && (raw != debounced))
            {
                debounced = raw;
                if (debounced == 0U)           /* a new, stable press */
                {
                    debounced_presses++;
                    GPIOA_ODR ^= (1U << LD2_PIN);
                }
            }
        }
    }
}
