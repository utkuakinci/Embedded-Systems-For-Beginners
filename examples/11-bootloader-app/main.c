/*
 * The application for the bootloader in ../11-bootloader.
 *
 * It is an ordinary program with one difference: app.ld links it to 0x08008000 (flash
 * sector 2) instead of 0x08000000, so its vector table is there too. The bootloader sets
 * VTOR to 0x08008000 before it jumps here. Without that, an interrupt would use the
 * bootloader's vector table and end up in the bootloader's Default_Handler.
 *
 * To prove that the vector table works, LD2 blinks from the SysTick interrupt
 * (SysTick_Handler, vector table offset 0x3C), not from a delay loop.
 *
 * Clocks: 16 MHz HSI.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)
#define GPIOA_ODR       (*(volatile uint32_t *)0x40020014U)

#define USART2_SR       (*(volatile uint32_t *)0x40004400U)
#define USART2_DR       (*(volatile uint32_t *)0x40004404U)
#define USART2_BRR      (*(volatile uint32_t *)0x40004408U)
#define USART2_CR1      (*(volatile uint32_t *)0x4000440CU)

#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)
#define SCB_VTOR        (*(volatile uint32_t *)0xE000ED08U)  /* PM0214, 4.4.4 */

#define APP_ADDRESS     0x08008000U              /* must match ORIGIN(FLASH) in app.ld */

#define LD2_PIN         5U
#define TX_PIN          2U
#define RX_PIN          3U

/* Watch in the debugger */
volatile uint32_t ticks;

void SysTick_Handler(void)
{
    ticks++;
    if ((ticks % 250U) == 0U)
    {
        GPIOA_ODR ^= (1U << LD2_PIN);            /* 2 Hz: different from the bootloader's steady LD2 */
    }
}

static void uart_puts(const char *s)
{
    while (*s != '\0')
    {
        while ((USART2_SR & (1U << 7)) == 0U)
        {
        }
        USART2_DR = (uint8_t)*s++;
    }
}

int main(void)
{
    /* The bootloader has already done this. Doing it again costs nothing, and it is
       right even if the application is started some other way. */
    SCB_VTOR = APP_ADDRESS;

    RCC_AHB1ENR |= (1U << 0);                    /* GPIOAEN */
    RCC_APB1ENR |= (1U << 17);                   /* USART2EN */

    GPIOA_MODER &= ~(3U << (LD2_PIN * 2U));
    GPIOA_MODER |=  (1U << (LD2_PIN * 2U));

    GPIOA_MODER &= ~((3U << (TX_PIN * 2U)) | (3U << (RX_PIN * 2U)));
    GPIOA_MODER |=  (2U << (TX_PIN * 2U)) | (2U << (RX_PIN * 2U));
    GPIOA_AFRL  &= ~((0xFU << (TX_PIN * 4U)) | (0xFU << (RX_PIN * 4U)));
    GPIOA_AFRL  |=  (7U << (TX_PIN * 4U)) | (7U << (RX_PIN * 4U));
    USART2_BRR = (8U << 4) | 11U;                /* 115200 baud at 16 MHz */
    USART2_CR1 = (1U << 13) | (1U << 3);         /* UE, TE */

    uart_puts("Hello from the application at 0x08008000!\r\n");

    SYST_RVR = 16000U - 1U;                      /* 1 ms */
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 1) | (1U << 0);   /* processor clock, interrupt, on */

    while (1)
    {
        __asm volatile ("wfi");                  /* nothing to do between interrupts */
    }
}
