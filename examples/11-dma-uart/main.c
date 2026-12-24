/*
 * DMA + UART: receive and send through the ST-LINK virtual COM port without one
 * interrupt per byte.
 *
 *   Receiving: DMA1 Stream 5, channel 4 = USART2_RX (RM0390, Table 28), circular mode.
 *     The DMA writes every received byte into rx_buffer[] and wraps around at the end.
 *     Three events tell the CPU that new bytes are there:
 *       - half transfer   (the first half of rx_buffer[] is full)
 *       - transfer complete (the second half is full, the DMA starts again at 0)
 *       - IDLE line       (USART2: the line has been quiet for one frame, the sender paused)
 *     IDLE is the important one: a short message ("hello\r") never fills half the buffer.
 *
 *   Sending: DMA1 Stream 6, channel 4 = USART2_TX (RM0390, Table 28), normal mode.
 *     The CPU fills tx_buffer[], tells the DMA "send N bytes", and goes on.
 *     The transfer-complete interrupt says that tx_buffer[] may be used again.
 *
 * The board answers every burst of characters you send with its length and an
 * upper-case copy, for example "got 5: HELLO". A burst ends when the line goes quiet:
 * a typed key is a burst of 1, a pasted sentence is one burst.
 *
 * Clocks: 16 MHz HSI, APB1 = 16 MHz.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)

/* USART2: base 0x40004400 (RM0390, section 25.6) */
#define USART2_SR       (*(volatile uint32_t *)0x40004400U)
#define USART2_DR_ADDRESS 0x40004404U
#define USART2_DR       (*(volatile uint32_t *)USART2_DR_ADDRESS)
#define USART2_BRR      (*(volatile uint32_t *)0x40004408U)
#define USART2_CR1      (*(volatile uint32_t *)0x4000440CU)
#define USART2_CR3      (*(volatile uint32_t *)0x40004414U)  /* + 0x14: DMAT, DMAR */

/* DMA1: base 0x40026000 (RM0390, section 9.5). Stream x registers start at 0x10 + 0x18 * x. */
#define DMA1_HISR       (*(volatile uint32_t *)0x40026004U)  /* + 0x04: flags of streams 4-7 */
#define DMA1_HIFCR      (*(volatile uint32_t *)0x4002600CU)  /* + 0x0C: write 1 to clear them */

#define DMA1_S5CR       (*(volatile uint32_t *)0x40026088U)  /* 0x10 + 0x18 * 5 = 0x88 */
#define DMA1_S5NDTR     (*(volatile uint32_t *)0x4002608CU)
#define DMA1_S5PAR      (*(volatile uint32_t *)0x40026090U)
#define DMA1_S5M0AR     (*(volatile uint32_t *)0x40026094U)

#define DMA1_S6CR       (*(volatile uint32_t *)0x400260A0U)  /* 0x10 + 0x18 * 6 = 0xA0 */
#define DMA1_S6NDTR     (*(volatile uint32_t *)0x400260A4U)
#define DMA1_S6PAR      (*(volatile uint32_t *)0x400260A8U)
#define DMA1_S6M0AR     (*(volatile uint32_t *)0x400260ACU)

/* Flags in DMA1_HISR (RM0390, 9.5.2): stream 5 uses bits 6-11, stream 6 bits 16-21 */
#define S5_TEIF         (1U << 9)
#define S5_HTIF         (1U << 10)
#define S5_TCIF         (1U << 11)
#define S5_ALL          (0x3DU << 6)
#define S6_TEIF         (1U << 19)
#define S6_TCIF         (1U << 21)
#define S6_ALL          (0x3DU << 16)

#define NVIC_ISER0      (*(volatile uint32_t *)0xE000E100U)
#define NVIC_ISER1      (*(volatile uint32_t *)0xE000E104U)
#define NVIC_IPR_BYTE(n) (*(volatile uint8_t *)(0xE000E400U + (n)))

/* RM0390, Table 38 */
#define DMA1_STREAM5_IRQn 16U
#define DMA1_STREAM6_IRQn 17U
#define USART2_IRQn       38U

#define TX_PIN          2U
#define RX_PIN          3U

#define SR_IDLE         (1U << 4)

#define RX_SIZE         64U
#define TX_SIZE         96U

static volatile uint8_t rx_buffer[RX_SIZE];      /* written only by the DMA */
static volatile uint8_t tx_buffer[TX_SIZE];      /* read only by the DMA while tx_busy = 1 */

static volatile uint32_t rx_head;                /* where the DMA will write next (set by interrupts) */
static volatile uint32_t rx_event;               /* new bytes have arrived */
static volatile uint32_t tx_busy;

/* Watch these in the debugger */
volatile uint32_t idle_events;
volatile uint32_t half_events;
volatile uint32_t full_events;
volatile uint32_t bytes_received;
volatile uint32_t dma_errors;

/* Where is the DMA now? NDTR counts down from RX_SIZE to 1, then reloads (circular mode). */
static uint32_t rx_position(void)
{
    return (RX_SIZE - DMA1_S5NDTR) % RX_SIZE;
}

void DMA1_Stream5_IRQHandler(void)               /* receiving */
{
    uint32_t flags = DMA1_HISR;

    if ((flags & S5_HTIF) != 0U)
    {
        DMA1_HIFCR = S5_HTIF;
        half_events++;
    }
    if ((flags & S5_TCIF) != 0U)
    {
        DMA1_HIFCR = S5_TCIF;
        full_events++;
    }
    if ((flags & S5_TEIF) != 0U)
    {
        DMA1_HIFCR = S5_TEIF;
        dma_errors++;
    }

    rx_head  = rx_position();
    rx_event = 1U;
}

void DMA1_Stream6_IRQHandler(void)               /* sending */
{
    uint32_t flags = DMA1_HISR;

    if ((flags & S6_TCIF) != 0U)
    {
        DMA1_HIFCR = S6_TCIF;
        tx_busy = 0U;                            /* tx_buffer[] is free again */
    }
    if ((flags & S6_TEIF) != 0U)
    {
        DMA1_HIFCR = S6_TEIF;
        dma_errors++;
        tx_busy = 0U;
    }
}

void USART2_IRQHandler(void)
{
    if ((USART2_SR & SR_IDLE) != 0U)
    {
        (void)USART2_DR;                         /* IDLE is cleared by reading SR, then DR (RM0390, 25.6.1) */
        idle_events++;                           /* the DMA has already taken the data: DR is not "lost" */
        rx_head  = rx_position();
        rx_event = 1U;
    }
}

static void tx_start(uint32_t length)
{
    tx_busy = 1U;
    DMA1_S6CR &= ~1U;                            /* EN = 0 (it already is after the last transfer) */
    while ((DMA1_S6CR & 1U) != 0U)
    {
    }
    DMA1_HIFCR  = S6_ALL;                        /* old flags must be cleared before EN (RM0390, 9.3.18) */
    DMA1_S6M0AR = (uint32_t)tx_buffer;
    DMA1_S6NDTR = length;
    DMA1_S6CR  |= 1U;                            /* EN: the DMA now feeds USART2 byte by byte */
}

static uint32_t append(uint32_t n, const char *s)
{
    while ((*s != '\0') && (n < TX_SIZE))
    {
        tx_buffer[n++] = (uint8_t)*s++;
    }
    return n;
}

static uint32_t append_u(uint32_t n, uint32_t value)
{
    char digits[10];
    uint32_t count = 0U;

    do
    {
        digits[count++] = (char)('0' + (value % 10U));
        value /= 10U;
    } while (value != 0U);

    while ((count > 0U) && (n < TX_SIZE))
    {
        tx_buffer[n++] = (uint8_t)digits[--count];
    }
    return n;
}

static void send_text(const char *s)
{
    while (tx_busy != 0U)
    {
    }
    tx_start(append(0U, s));
}

static void uart_init(void)
{
    GPIOA_MODER &= ~((3U << (TX_PIN * 2U)) | (3U << (RX_PIN * 2U)));
    GPIOA_MODER |=  (2U << (TX_PIN * 2U)) | (2U << (RX_PIN * 2U));
    GPIOA_AFRL  &= ~((0xFU << (TX_PIN * 4U)) | (0xFU << (RX_PIN * 4U)));
    GPIOA_AFRL  |=  (7U << (TX_PIN * 4U)) | (7U << (RX_PIN * 4U));   /* AF7 = USART2 */

    USART2_BRR = (8U << 4) | 11U;                /* 115200 baud at 16 MHz (07-uart-echo) */
    USART2_CR3 = (1U << 7)                       /* DMAT: request the TX DMA when TXE = 1 */
               | (1U << 6);                      /* DMAR: request the RX DMA when RXNE = 1 */
    USART2_CR1 = (1U << 13)                      /* UE */
               | (1U << 4)                       /* IDLEIE: interrupt when the line goes quiet */
               | (1U << 3)                       /* TE */
               | (1U << 2);                      /* RE */
}

static void dma_init(void)
{
    /* Stream 5: USART2 RX, peripheral to memory, circular */
    DMA1_S5CR = 0U;
    while ((DMA1_S5CR & 1U) != 0U)
    {
    }
    DMA1_HIFCR  = S5_ALL;
    DMA1_S5PAR  = USART2_DR_ADDRESS;
    DMA1_S5M0AR = (uint32_t)rx_buffer;
    DMA1_S5NDTR = RX_SIZE;
    DMA1_S5CR   = (4U << 25)                     /* CHSEL = 4: USART2_RX */
                | (2U << 16)                     /* PL = high: received bytes must not wait */
                | (1U << 10)                     /* MINC */
                | (1U << 8)                      /* CIRC */
                | (0U << 6)                      /* DIR = peripheral to memory */
                | (1U << 4) | (1U << 3) | (1U << 2);   /* TCIE, HTIE, TEIE */
    DMA1_S5CR  |= 1U;                            /* EN */

    /* Stream 6: USART2 TX, memory to peripheral, started by tx_start() */
    DMA1_S6CR = 0U;
    while ((DMA1_S6CR & 1U) != 0U)
    {
    }
    DMA1_HIFCR = S6_ALL;
    DMA1_S6PAR = USART2_DR_ADDRESS;
    DMA1_S6CR  = (4U << 25)                      /* CHSEL = 4: USART2_TX */
               | (1U << 16)                      /* PL = medium */
               | (1U << 10)                      /* MINC */
               | (1U << 6)                       /* DIR = memory to peripheral */
               | (1U << 4) | (1U << 2);          /* TCIE, TEIE */
    /* Byte-wide on both sides: MSIZE = PSIZE = 00 (8 bits) */

    NVIC_IPR_BYTE(DMA1_STREAM5_IRQn) = (uint8_t)(5U << 4);
    NVIC_IPR_BYTE(DMA1_STREAM6_IRQn) = (uint8_t)(5U << 4);
    NVIC_IPR_BYTE(USART2_IRQn)       = (uint8_t)(5U << 4);
    NVIC_ISER0 = (1U << DMA1_STREAM5_IRQn) | (1U << DMA1_STREAM6_IRQn);
    NVIC_ISER1 = (1U << (USART2_IRQn - 32U));
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 21);       /* GPIOAEN, DMA1EN */
    RCC_APB1ENR |= (1U << 17);                   /* USART2EN */

    dma_init();                                  /* streams ready before the USART asks for data */
    uart_init();

    send_text("\r\nDMA + UART: type or paste something.\r\n");

    uint32_t rx_tail = 0U;                       /* the next byte we have not looked at yet */

    while (1)
    {
        if (rx_event == 0U)
        {
            continue;
        }
        rx_event = 0U;

        uint32_t head = rx_head;
        if (head == rx_tail)
        {
            continue;                            /* nothing new (for example HT and IDLE for the same bytes) */
        }

        while (tx_busy != 0U)                    /* wait until tx_buffer[] is free */
        {
        }

        /* New bytes are rx_buffer[rx_tail] up to rx_buffer[head - 1], perhaps wrapping around */
        uint32_t count = (head + RX_SIZE - rx_tail) % RX_SIZE;
        bytes_received += count;

        uint32_t n = append(0U, "got ");
        n = append_u(n, count);
        n = append(n, ": ");
        while (rx_tail != head)
        {
            uint8_t c = rx_buffer[rx_tail];
            rx_tail = (rx_tail + 1U) % RX_SIZE;

            if ((c >= 'a') && (c <= 'z'))
            {
                c = (uint8_t)(c - 'a' + 'A');
            }
            if ((c != '\r') && (c != '\n') && (n < TX_SIZE))
            {
                tx_buffer[n++] = c;
            }
        }
        n = append(n, "\r\n");

        tx_start(n);                             /* returns at once: the DMA does the sending */
    }
}
