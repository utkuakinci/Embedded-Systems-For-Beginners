/*
 * Blink the green LED LD2 (PA5) on the Nucleo-F446RE using registers only.
 * No HAL, no CMSIS headers: every address comes from the datasheet (DS10693)
 * and the reference manual (RM0390).
 *
 * After reset the chip runs from the internal 16 MHz HSI oscillator,
 * so no clock setup is needed here.
 */

#include <stdint.h>

#define RCC_AHB1ENR  (*(volatile uint32_t *)0x40023830U)  /* RCC base 0x40023800 + 0x30 */
#define GPIOA_MODER  (*(volatile uint32_t *)0x40020000U)  /* GPIOA base 0x40020000 + 0x00 */
#define GPIOA_ODR    (*(volatile uint32_t *)0x40020014U)  /* GPIOA base + 0x14 */

#define LED_PIN      5U

static void delay(volatile uint32_t count)
{
    /* volatile: the compiler must not remove this "useless" loop */
    while (count > 0U)
    {
        count--;
    }
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0);                 /* GPIOAEN: switch on the clock of port A */

    GPIOA_MODER &= ~(3U << (LED_PIN * 2U));   /* clear the two mode bits of PA5 */
    GPIOA_MODER |=  (1U << (LED_PIN * 2U));   /* 01 = general-purpose output */

    while (1)
    {
        GPIOA_ODR ^= (1U << LED_PIN);         /* toggle PA5 */
        delay(500000U);
    }
}
