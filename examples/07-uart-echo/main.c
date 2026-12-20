/*
 * UART: talk to a serial terminal on the PC through the ST-LINK's virtual COM port.
 *
 *   - USART2 on PA2 (TX) and PA3 (RX), which the Nucleo connects to the ST-LINK (UM1724, 7.10)
 *   - 115200 baud, 8 data bits, no parity, 1 stop bit ("115200 8N1")
 *   - Receiving uses the RXNE interrupt: USART2_IRQHandler (position 38) puts every
 *     received byte into a ring buffer, and the main loop takes them out.
 *
 * The board echoes everything you type. "1" switches LD2 on, "0" switches it off.
 *
 * Clocks: 16 MHz HSI, APB1 = 16 MHz.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)
#define GPIOA_BSRR      (*(volatile uint32_t *)0x40020018U)

/* USART2: base 0x40004400 (RM0390, section 25.6) */
#define USART2_SR       (*(volatile uint32_t *)0x40004400U)  /* + 0x00 status */
#define USART2_DR       (*(volatile uint32_t *)0x40004404U)  /* + 0x04 data */
#define USART2_BRR      (*(volatile uint32_t *)0x40004408U)  /* + 0x08 baud rate */
#define USART2_CR1      (*(volatile uint32_t *)0x4000440CU)  /* + 0x0C control 1 */

#define NVIC_ISER1      (*(volatile uint32_t *)0xE000E104U)  /* interrupts 32-63 */
#define NVIC_IPR_BYTE(n) (*(volatile uint8_t *)(0xE000E400U + (n)))

#define USART2_IRQn     38U
#define LD2_PIN         5U
#define TX_PIN          2U
#define RX_PIN          3U

#define SR_ORE          (1U << 3)
#define SR_RXNE         (1U << 5)
#define SR_TXE          (1U << 7)

/* Ring buffer: the interrupt writes at head, the main loop reads at tail */
#define RX_SIZE         64U                  /* a power of two, so "& (RX_SIZE - 1)" wraps around */

static volatile uint8_t  rx_buffer[RX_SIZE];
static volatile uint32_t rx_head;
static volatile uint32_t rx_tail;

/* Watch these in the debugger */
volatile uint32_t received;                  /* bytes the interrupt has received */
volatile uint32_t overruns;                  /* a byte arrived before the previous one was read */
volatile uint32_t dropped;                   /* the ring buffer was full */

void USART2_IRQHandler(void)
{
    uint32_t status = USART2_SR;

    if ((status & (SR_RXNE | SR_ORE)) != 0U)
    {
        uint8_t byte = (uint8_t)USART2_DR;   /* reading DR clears RXNE, and ORE after reading SR */

        if ((status & SR_ORE) != 0U)
        {
            overruns++;
        }

        uint32_t next = (rx_head + 1U) & (RX_SIZE - 1U);
        if (next != rx_tail)
        {
            rx_buffer[rx_head] = byte;
            rx_head = next;
            received++;
        }
        else
        {
            dropped++;
        }
    }
}

static int uart_getc(uint8_t *byte)
{
    if (rx_tail == rx_head)
    {
        return 0;                            /* nothing received */
    }
    *byte = rx_buffer[rx_tail];
    rx_tail = (rx_tail + 1U) & (RX_SIZE - 1U);
    return 1;
}

static void uart_putc(char c)
{
    while ((USART2_SR & SR_TXE) == 0U)       /* wait until the previous byte has moved on */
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

static void uart_init(void)
{
    GPIOA_MODER &= ~((3U << (TX_PIN * 2U)) | (3U << (RX_PIN * 2U)));
    GPIOA_MODER |=  (2U << (TX_PIN * 2U)) | (2U << (RX_PIN * 2U));     /* alternate function */
    GPIOA_AFRL  &= ~((0xFU << (TX_PIN * 4U)) | (0xFU << (RX_PIN * 4U)));
    GPIOA_AFRL  |=  (7U << (TX_PIN * 4U)) | (7U << (RX_PIN * 4U));     /* AF7 = USART2 */

    /* USARTDIV = 16 MHz / (16 x 115200) = 8.68 -> mantissa 8, fraction 0.68 x 16 = 11
       BRR = 0x8B gives 115 108 baud, 0.08 % too slow (RM0390, Table 152) */
    USART2_BRR = (8U << 4) | 11U;

    USART2_CR1 = (1U << 13)                  /* UE: USART on */
               | (1U << 5)                   /* RXNEIE: interrupt when a byte arrives */
               | (1U << 3)                   /* TE: transmitter on */
               | (1U << 2);                  /* RE: receiver on */

    NVIC_IPR_BYTE(USART2_IRQn) = (uint8_t)(5U << 4);
    NVIC_ISER1 = (1U << (USART2_IRQn - 32U));
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0);                /* GPIOAEN */
    RCC_APB1ENR |= (1U << 17);               /* USART2EN */

    GPIOA_MODER &= ~(3U << (LD2_PIN * 2U));
    GPIOA_MODER |=  (1U << (LD2_PIN * 2U));  /* LD2: output */

    uart_init();

    uart_puts("\r\nHello from the Nucleo-F446RE!\r\n");
    uart_puts("Type something. 1 = LED on, 0 = LED off.\r\n> ");

    while (1)
    {
        uint8_t byte;

        if (uart_getc(&byte) != 0)
        {
            if (byte == '\r')                /* Enter sends a carriage return */
            {
                uart_puts("\r\n> ");
            }
            else
            {
                uart_putc((char)byte);       /* echo */
            }

            if (byte == '1')
            {
                GPIOA_BSRR = (1U << LD2_PIN);
            }
            else if (byte == '0')
            {
                GPIOA_BSRR = (1U << (LD2_PIN + 16U));
            }
        }
    }
}
