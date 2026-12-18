/*
 * GPIO input with polling: the on-board LED LD2 (PA5) is on while the user button B1 (PC13)
 * is pressed. B1 connects PC13 to GND when pressed, and the board has a pull-up resistor,
 * so PC13 reads 1 when released and 0 when pressed (active-low).
 */

#include <stdint.h>

#define RCC_AHB1ENR   (*(volatile uint32_t *)0x40023830U)

#define GPIOA_MODER   (*(volatile uint32_t *)0x40020000U)
#define GPIOA_BSRR    (*(volatile uint32_t *)0x40020018U)

#define GPIOC_MODER   (*(volatile uint32_t *)0x40020800U)  /* GPIOC base 0x40020800 + 0x00 */
#define GPIOC_PUPDR   (*(volatile uint32_t *)0x4002080CU)  /* + 0x0C */
#define GPIOC_IDR     (*(volatile uint32_t *)0x40020810U)  /* + 0x10 */

#define LD2_PIN       5U
#define B1_PIN        13U

int main(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 2);     /* GPIOAEN and GPIOCEN */

    GPIOA_MODER &= ~(3U << (LD2_PIN * 2U));
    GPIOA_MODER |=  (1U << (LD2_PIN * 2U));   /* PA5: output */

    GPIOC_MODER &= ~(3U << (B1_PIN * 2U));    /* PC13: 00 = input (also the reset value) */
    GPIOC_PUPDR &= ~(3U << (B1_PIN * 2U));    /* no internal pull: the board has one */

    while (1)
    {
        if ((GPIOC_IDR & (1U << B1_PIN)) == 0U)   /* 0 = pressed */
        {
            GPIOA_BSRR = (1U << LD2_PIN);              /* LED on */
        }
        else
        {
            GPIOA_BSRR = (1U << (LD2_PIN + 16U));      /* LED off */
        }
    }
}
