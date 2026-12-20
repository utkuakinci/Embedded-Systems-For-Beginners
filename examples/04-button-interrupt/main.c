/*
 * External interrupt: the main loop blinks LD2 (PA5). Each press of B1 (PC13) triggers
 * the EXTI line 13 interrupt, and the handler switches between slow and fast blinking.
 *
 * Path of the signal: PC13 -> SYSCFG_EXTICR4 selects port C for line 13 -> EXTI detects
 * the falling edge -> NVIC -> EXTI15_10_IRQHandler (position 40 in the vector table).
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)  /* RCC + 0x30 */
#define RCC_APB2ENR     (*(volatile uint32_t *)0x40023844U)  /* RCC + 0x44 */

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_ODR       (*(volatile uint32_t *)0x40020014U)
#define GPIOC_MODER     (*(volatile uint32_t *)0x40020800U)

#define SYSCFG_EXTICR4  (*(volatile uint32_t *)0x40013814U)  /* SYSCFG 0x40013800 + 0x14 */

#define EXTI_IMR        (*(volatile uint32_t *)0x40013C00U)  /* EXTI 0x40013C00 + 0x00 */
#define EXTI_RTSR       (*(volatile uint32_t *)0x40013C08U)  /* + 0x08 */
#define EXTI_FTSR       (*(volatile uint32_t *)0x40013C0CU)  /* + 0x0C */
#define EXTI_PR         (*(volatile uint32_t *)0x40013C14U)  /* + 0x14 */

/* NVIC: part of the Cortex-M4 core */
#define NVIC_ISER1      (*(volatile uint32_t *)0xE000E104U)  /* enables interrupts 32-63 */
#define NVIC_IPR_BYTE(n) (*(volatile uint8_t *)(0xE000E400U + (n)))

#define EXTI15_10_IRQn  40U
#define LD2_PIN         5U
#define B1_PIN          13U

/* Shared between the handler and main(): volatile, so main() reads it every time */
volatile uint32_t fast_mode;
volatile uint32_t press_count;

static void delay(volatile uint32_t count)
{
    while (count > 0U)
    {
        count--;
    }
}

/* The name must match the vector table in common/startup.c exactly */
void EXTI15_10_IRQHandler(void)
{
    if ((EXTI_PR & (1U << B1_PIN)) != 0U)
    {
        EXTI_PR = (1U << B1_PIN);      /* clear the pending bit by writing 1 (rc_w1) */
        fast_mode ^= 1U;               /* keep the handler short: just change a flag */
        press_count++;
    }
}

int main(void)
{
    /* 1. Clocks: GPIOA, GPIOC, and SYSCFG (on APB2) */
    RCC_AHB1ENR |= (1U << 0) | (1U << 2);       /* GPIOAEN, GPIOCEN */
    RCC_APB2ENR |= (1U << 14);                  /* SYSCFGEN */

    /* 2. Pins: PA5 output, PC13 input */
    GPIOA_MODER &= ~(3U << (LD2_PIN * 2U));
    GPIOA_MODER |=  (1U << (LD2_PIN * 2U));
    GPIOC_MODER &= ~(3U << (B1_PIN * 2U));

    /* 3. SYSCFG: connect EXTI line 13 to port C (EXTI13[3:0] = 0010, bits 7:4) */
    SYSCFG_EXTICR4 &= ~(0xFU << 4);
    SYSCFG_EXTICR4 |=  (0x2U << 4);

    /* 4. EXTI: falling edge only (press = high to low), then unmask line 13 */
    EXTI_RTSR &= ~(1U << B1_PIN);
    EXTI_FTSR |=  (1U << B1_PIN);
    EXTI_PR    =  (1U << B1_PIN);               /* clear anything pending from before */
    EXTI_IMR  |=  (1U << B1_PIN);

    /* 5. NVIC: priority, then enable interrupt 40 */
    NVIC_IPR_BYTE(EXTI15_10_IRQn) = (uint8_t)(5U << 4);   /* only the upper 4 bits exist */
    NVIC_ISER1 = (1U << (EXTI15_10_IRQn - 32U));

    while (1)
    {
        GPIOA_ODR ^= (1U << LD2_PIN);
        delay(fast_mode ? 100000U : 500000U);
    }
}
