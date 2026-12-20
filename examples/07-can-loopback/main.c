/*
 * CAN: send messages and receive them again, with no transceiver and no wires.
 *
 *   - CAN1 in loopback + silent mode (RM0390, section 30.5.3): the transmitter is
 *     connected to the receiver inside the chip, the pins are not used at all.
 *   - 500 kbit/s: 16 tq per bit, sample point at 87.5 %
 *   - Filter bank 0 lets every message through into receive FIFO 0.
 *
 * Once per second, the program sends a message with 2 data bytes (a counter),
 * alternating between the IDs 0x100 and 0x200, then prints what arrived in the
 * receive FIFO to the serial terminal (USART2, 115200 baud).
 *
 * Clocks: 16 MHz HSI, APB1 = 16 MHz.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)

#define USART2_SR       (*(volatile uint32_t *)0x40004400U)
#define USART2_DR       (*(volatile uint32_t *)0x40004404U)
#define USART2_BRR      (*(volatile uint32_t *)0x40004408U)
#define USART2_CR1      (*(volatile uint32_t *)0x4000440CU)

/* CAN1: base 0x40006400 (RM0390, section 30.9) */
#define CAN_REG(offset) (*(volatile uint32_t *)(0x40006400U + (offset)))
#define CAN1_MCR        CAN_REG(0x000U)      /* master control */
#define CAN1_MSR        CAN_REG(0x004U)      /* master status */
#define CAN1_TSR        CAN_REG(0x008U)      /* transmit status */
#define CAN1_RF0R       CAN_REG(0x00CU)      /* receive FIFO 0 */
#define CAN1_BTR        CAN_REG(0x01CU)      /* bit timing */
#define CAN1_TI0R       CAN_REG(0x180U)      /* transmit mailbox 0: identifier */
#define CAN1_TDT0R      CAN_REG(0x184U)      /*                     length */
#define CAN1_TDL0R      CAN_REG(0x188U)      /*                     data bytes 0-3 */
#define CAN1_TDH0R      CAN_REG(0x18CU)      /*                     data bytes 4-7 */
#define CAN1_RI0R       CAN_REG(0x1B0U)      /* receive FIFO 0 output: identifier */
#define CAN1_RDT0R      CAN_REG(0x1B4U)      /*                        length */
#define CAN1_RDL0R      CAN_REG(0x1B8U)      /*                        data bytes 0-3 */
#define CAN1_FMR        CAN_REG(0x200U)      /* filter master */
#define CAN1_FM1R       CAN_REG(0x204U)      /* filter mode: mask or list */
#define CAN1_FS1R       CAN_REG(0x20CU)      /* filter scale: 16 or 32 bits */
#define CAN1_FFA1R      CAN_REG(0x214U)      /* filter FIFO assignment */
#define CAN1_FA1R       CAN_REG(0x21CU)      /* filter activation */
#define CAN1_F0R1       CAN_REG(0x240U)      /* filter bank 0: identifier */
#define CAN1_F0R2       CAN_REG(0x244U)      /* filter bank 0: mask */

#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)

#define MCR_INRQ        (1U << 0)            /* request initialization mode */
#define MCR_SLEEP       (1U << 1)            /* request sleep mode, set after reset */
#define MSR_INAK        (1U << 0)            /* in initialization mode */
#define MSR_SLAK        (1U << 1)            /* in sleep mode */
#define TSR_TXOK0       (1U << 1)
#define TSR_TME0        (1U << 26)           /* transmit mailbox 0 empty */
#define RF0R_FMP0       (3U << 0)            /* number of messages waiting in FIFO 0 */
#define RF0R_RFOM0      (1U << 5)            /* release the oldest message */
#define TI0R_TXRQ       (1U << 0)

#define TIMEOUT         1000000U

/* Watch these in the debugger */
volatile uint32_t sent_count;
volatile uint32_t received_count;
volatile uint32_t last_id;
volatile uint32_t last_data;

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

static void uart_puthex(uint32_t value, uint32_t digits)
{
    static const char hex[] = "0123456789ABCDEF";
    while (digits > 0U)
    {
        digits--;
        uart_putc(hex[(value >> (digits * 4U)) & 0x0FU]);
    }
}

/* ---- CAN ---- */

static uint32_t can_init(void)
{
    uint32_t t;

    /* 1. Leave sleep mode, enter initialization mode */
    CAN1_MCR = (CAN1_MCR & ~MCR_SLEEP) | MCR_INRQ;
    for (t = 0U; (t < TIMEOUT) && ((CAN1_MSR & (MSR_INAK | MSR_SLAK)) != MSR_INAK); t++)
    {
    }
    if (t == TIMEOUT)
    {
        return 0U;
    }

    /* 2. Bit timing: tq = 2 / 16 MHz = 125 ns, 1 + 13 + 2 = 16 tq = 2 us -> 500 kbit/s */
    CAN1_BTR = (1U << 31)                    /* SILM: silent, the TX pin stays recessive */
             | (1U << 30)                    /* LBKM: loopback, TX goes straight to RX inside the chip */
             | (0U << 24)                    /* SJW = 1 tq */
             | (1U << 20)                    /* TS2 = 2 tq */
             | (12U << 16)                   /* TS1 = 13 tq */
             | (1U << 0);                    /* BRP: prescaler 2 */

    /* 3. Filter bank 0: one 32-bit filter in mask mode, mask 0 = "don't compare any bit" */
    CAN1_FMR   |=  (1U << 0);                /* FINIT: filters can be changed */
    CAN1_FA1R  &= ~(1U << 0);                /* bank 0 off while it is changed */
    CAN1_FS1R  |=  (1U << 0);                /* 32-bit scale */
    CAN1_FM1R  &= ~(1U << 0);                /* mask mode */
    CAN1_FFA1R &= ~(1U << 0);                /* matching messages go to FIFO 0 */
    CAN1_F0R1   = 0U;                        /* identifier to compare with */
    CAN1_F0R2   = 0U;                        /* mask: 1 = this bit must match, 0 = any value */
    CAN1_FA1R  |=  (1U << 0);                /* bank 0 on */
    CAN1_FMR   &= ~(1U << 0);                /* filters active */

    /* 4. Leave initialization mode. The CAN waits for 11 recessive bits, then joins the bus. */
    CAN1_MCR &= ~MCR_INRQ;
    for (t = 0U; (t < TIMEOUT) && ((CAN1_MSR & MSR_INAK) != 0U); t++)
    {
    }
    return (t < TIMEOUT) ? 1U : 0U;
}

static uint32_t can_send(uint32_t id, uint32_t length, uint32_t data_low)
{
    if ((CAN1_TSR & TSR_TME0) == 0U)         /* mailbox 0 still busy */
    {
        return 0U;
    }
    CAN1_TI0R  = id << 21;                   /* standard 11-bit ID in bits 31:21, data frame */
    CAN1_TDT0R = length;                     /* DLC: 0 to 8 bytes */
    CAN1_TDL0R = data_low;                   /* byte 0 in bits 7:0, byte 1 in bits 15:8, ... */
    CAN1_TDH0R = 0U;
    CAN1_TI0R |= TI0R_TXRQ;                  /* send */
    return 1U;
}

static void can_print_received(void)
{
    while ((CAN1_RF0R & RF0R_FMP0) != 0U)
    {
        uint32_t id     = CAN1_RI0R >> 21;
        uint32_t length = CAN1_RDT0R & 0x0FU;
        uint32_t data   = CAN1_RDL0R;
        CAN1_RF0R = RF0R_RFOM0;              /* free the FIFO slot for the next message */

        received_count++;
        last_id   = id;
        last_data = data;

        uart_puts("  received ID 0x");
        uart_puthex(id, 3U);
        uart_puts(", data:");
        for (uint32_t i = 0U; (i < length) && (i < 4U); i++)
        {
            uart_putc(' ');
            uart_puthex(data >> (i * 8U), 2U);
        }
        uart_puts("\r\n");
    }
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0);                /* GPIOAEN */
    RCC_APB1ENR |= (1U << 17) | (1U << 25);  /* USART2EN, CAN1EN */

    SYST_RVR = 16000U - 1U;                  /* 1 ms at 16 MHz */
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 0);

    uart_init();
    uart_puts("\r\nCAN1 loopback test, 500 kbit/s\r\n");

    if (can_init() == 0U)
    {
        uart_puts("CAN1 did not finish its initialization.\r\n");
        while (1)
        {
        }
    }

    uint32_t counter = 0U;

    while (1)
    {
        uint32_t id = ((counter & 1U) == 0U) ? 0x100U : 0x200U;

        if (can_send(id, 2U, counter & 0xFFFFU) != 0U)
        {
            uart_puts("sent ID 0x");
            uart_puthex(id, 3U);
            uart_puts("\r\n");
        }

        delay_ms(10U);                       /* one message takes well under 1 ms at 500 kbit/s */

        if ((CAN1_TSR & TSR_TXOK0) != 0U)
        {
            sent_count++;
        }
        can_print_received();

        counter++;
        delay_ms(990U);
    }
}
