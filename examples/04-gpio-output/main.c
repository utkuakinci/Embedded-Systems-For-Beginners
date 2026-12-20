/*
 * GPIO output: blink an external LED on PA6 (Arduino D12) and the on-board LED LD2 (PA5)
 * in turn. Wiring: PA6 -> 330 ohm -> LED anode, LED cathode -> GND.
 *
 * Shows the output registers: MODER, OTYPER, OSPEEDR, PUPDR and BSRR (RM0390, section 7.4).
 */

#include <stdint.h>

#define RCC_AHB1ENR    (*(volatile uint32_t *)0x40023830U)  /* RCC base 0x40023800 + 0x30 */

#define GPIOA_BASE     0x40020000U
#define GPIOA_MODER    (*(volatile uint32_t *)(GPIOA_BASE + 0x00U))
#define GPIOA_OTYPER   (*(volatile uint32_t *)(GPIOA_BASE + 0x04U))
#define GPIOA_OSPEEDR  (*(volatile uint32_t *)(GPIOA_BASE + 0x08U))
#define GPIOA_PUPDR    (*(volatile uint32_t *)(GPIOA_BASE + 0x0CU))
#define GPIOA_BSRR     (*(volatile uint32_t *)(GPIOA_BASE + 0x18U))

#define LD2_PIN        5U   /* on-board green LED */
#define EXT_LED_PIN    6U   /* external LED on the breadboard */

static void delay(volatile uint32_t count)
{
    while (count > 0U)
    {
        count--;
    }
}

/* Make one pin of port A a push-pull output, low speed, no pull resistor */
static void gpioa_make_output(uint32_t pin)
{
    GPIOA_MODER   &= ~(3U << (pin * 2U));
    GPIOA_MODER   |=  (1U << (pin * 2U));   /* 01: general-purpose output */
    GPIOA_OTYPER  &= ~(1U << pin);          /* 0: push-pull */
    GPIOA_OSPEEDR &= ~(3U << (pin * 2U));   /* 00: low speed is enough for an LED */
    GPIOA_PUPDR   &= ~(3U << (pin * 2U));   /* 00: no pull-up, no pull-down */
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0);               /* GPIOAEN */

    gpioa_make_output(LD2_PIN);
    gpioa_make_output(EXT_LED_PIN);

    while (1)
    {
        /* One BSRR write: PA6 high and PA5 low at the same moment */
        GPIOA_BSRR = (1U << EXT_LED_PIN) | (1U << (LD2_PIN + 16U));
        delay(500000U);

        /* And the other way round */
        GPIOA_BSRR = (1U << LD2_PIN) | (1U << (EXT_LED_PIN + 16U));
        delay(500000U);
    }
}
