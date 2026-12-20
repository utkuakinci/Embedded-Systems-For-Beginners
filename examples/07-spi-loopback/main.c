/*
 * SPI: send bytes out of MOSI and read them back on MISO through a jumper wire.
 *
 *   - SPI1 as controller (master): SCK = PA5 (D13), MISO = PA6 (D12), MOSI = PA7 (D11)
 *   - Chip select on PB6 (D10), driven by software as a normal output
 *   - Mode 0 (CPOL = 0, CPHA = 0), 8 bits, most significant bit first, 1 MHz
 *
 * With a jumper wire from D11 to D12, every byte comes back as it was sent.
 * Without it, MISO is pulled up and every byte reads 0xFF.
 * Once per second, the result is printed to the serial terminal (USART2, 115200 baud).
 *
 * Clocks: 16 MHz HSI, APB2 = 16 MHz.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)
#define RCC_APB2ENR     (*(volatile uint32_t *)0x40023844U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_PUPDR     (*(volatile uint32_t *)0x4002000CU)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)

#define GPIOB_MODER     (*(volatile uint32_t *)0x40020400U)
#define GPIOB_BSRR      (*(volatile uint32_t *)0x40020418U)

#define USART2_SR       (*(volatile uint32_t *)0x40004400U)
#define USART2_DR       (*(volatile uint32_t *)0x40004404U)
#define USART2_BRR      (*(volatile uint32_t *)0x40004408U)
#define USART2_CR1      (*(volatile uint32_t *)0x4000440CU)

/* SPI1: base 0x40013000 (RM0390, section 26.7) */
#define SPI1_CR1        (*(volatile uint32_t *)0x40013000U)  /* + 0x00 control 1 */
#define SPI1_SR         (*(volatile uint32_t *)0x40013008U)  /* + 0x08 status */
#define SPI1_DR         (*(volatile uint32_t *)0x4001300CU)  /* + 0x0C data */

#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)

#define SR_RXNE         (1U << 0)
#define SR_TXE          (1U << 1)
#define SR_BSY          (1U << 7)

#define SCK_PIN         5U                   /* PA5 = D13, also LD2 */
#define MISO_PIN        6U                   /* PA6 = D12 */
#define MOSI_PIN        7U                   /* PA7 = D11 */
#define CS_PIN          6U                   /* PB6 = D10 */

#define LENGTH          4U

/* Watch these in the debugger */
volatile uint8_t  sent[LENGTH];
volatile uint8_t  received[LENGTH];
volatile uint32_t transfers;
volatile uint32_t mismatches;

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

/* ---- UART output, as in the UART echo example ---- */

static void uart_init(void)
{
    GPIOA_MODER &= ~((3U << (2U * 2U)) | (3U << (3U * 2U)));
    GPIOA_MODER |=  (2U << (2U * 2U)) | (2U << (3U * 2U));
    GPIOA_AFRL  &= ~((0xFU << (2U * 4U)) | (0xFU << (3U * 4U)));
    GPIOA_AFRL  |=  (7U << (2U * 4U)) | (7U << (3U * 4U));   /* PA2, PA3: AF7 = USART2 */
    USART2_BRR = (8U << 4) | 11U;                             /* 115200 baud at 16 MHz */
    USART2_CR1 = (1U << 13) | (1U << 3) | (1U << 2);          /* UE, TE, RE */
}

static void uart_putc(char c)
{
    while ((USART2_SR & (1U << 7)) == 0U)    /* TXE */
    {
    }
    USART2_DR = (uint8_t)c;
}

static void uart_puts(const char *s)
{
    while (*s != '\0')
    {
        uart_putc(*s++);
    }
}

static void uart_puthex8(uint8_t value)
{
    static const char digits[] = "0123456789ABCDEF";
    uart_putc(digits[value >> 4]);
    uart_putc(digits[value & 0x0FU]);
}

/* ---- SPI ---- */

static void spi_init(void)
{
    /* PA5, PA6, PA7: alternate function AF5 = SPI1 */
    GPIOA_MODER &= ~((3U << (SCK_PIN * 2U)) | (3U << (MISO_PIN * 2U)) | (3U << (MOSI_PIN * 2U)));
    GPIOA_MODER |=  (2U << (SCK_PIN * 2U)) | (2U << (MISO_PIN * 2U)) | (2U << (MOSI_PIN * 2U));
    GPIOA_AFRL  &= ~((0xFU << (SCK_PIN * 4U)) | (0xFU << (MISO_PIN * 4U)) | (0xFU << (MOSI_PIN * 4U)));
    GPIOA_AFRL  |=  (5U << (SCK_PIN * 4U)) | (5U << (MISO_PIN * 4U)) | (5U << (MOSI_PIN * 4U));
    GPIOA_PUPDR &= ~(3U << (MISO_PIN * 2U));
    GPIOA_PUPDR |=  (1U << (MISO_PIN * 2U)); /* pull-up: an unconnected MISO reads 0xFF */

    /* PB6: chip select, a normal output, high = not selected */
    GPIOB_BSRR  = (1U << CS_PIN);
    GPIOB_MODER &= ~(3U << (CS_PIN * 2U));
    GPIOB_MODER |=  (1U << (CS_PIN * 2U));

    SPI1_CR1 = (1U << 9)                     /* SSM: chip select is handled by software... */
             | (1U << 8)                     /* SSI: ...so tell the SPI it is never deselected */
             | (3U << 3)                     /* BR = 011: 16 MHz / 16 = 1 MHz */
             | (1U << 2);                    /* MSTR: controller. CPOL = CPHA = 0: mode 0 */
    SPI1_CR1 |= (1U << 6);                   /* SPE: SPI on */
}

/* Sends one byte and returns the byte that arrived at the same time */
static uint8_t spi_transfer(uint8_t out)
{
    while ((SPI1_SR & SR_TXE) == 0U)
    {
    }
    SPI1_DR = out;

    while ((SPI1_SR & SR_RXNE) == 0U)        /* 8 clock pulses later, a byte has come in */
    {
    }
    return (uint8_t)SPI1_DR;
}

static void cs_select(void)
{
    GPIOB_BSRR = (1U << (CS_PIN + 16U));     /* low = selected */
}

static void cs_release(void)
{
    while ((SPI1_SR & SR_BSY) != 0U)         /* wait until the last bit has left */
    {
    }
    GPIOB_BSRR = (1U << CS_PIN);
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 1);    /* GPIOAEN, GPIOBEN */
    RCC_APB1ENR |= (1U << 17);               /* USART2EN */
    RCC_APB2ENR |= (1U << 12);               /* SPI1EN */

    SYST_RVR = 16000U - 1U;                  /* 1 ms at 16 MHz */
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 0);

    uart_init();
    spi_init();

    uart_puts("\r\nSPI loopback: connect D11 (MOSI) to D12 (MISO).\r\n");

    uint8_t counter = 0U;

    while (1)
    {
        sent[0] = 0x55U;                     /* 01010101 */
        sent[1] = 0xAAU;                     /* 10101010 */
        sent[2] = 0x0FU;
        sent[3] = counter++;

        uint32_t ok = 1U;

        cs_select();
        for (uint32_t i = 0U; i < LENGTH; i++)
        {
            received[i] = spi_transfer(sent[i]);
            if (received[i] != sent[i])
            {
                ok = 0U;
            }
        }
        cs_release();

        transfers++;
        if (ok == 0U)
        {
            mismatches++;
        }

        uart_puts("sent ");
        for (uint32_t i = 0U; i < LENGTH; i++)
        {
            uart_puthex8(sent[i]);
            uart_putc(' ');
        }
        uart_puts("| received ");
        for (uint32_t i = 0U; i < LENGTH; i++)
        {
            uart_puthex8(received[i]);
            uart_putc(' ');
        }
        uart_puts((ok != 0U) ? "| OK\r\n" : "| different\r\n");

        delay_ms(1000U);
    }
}
