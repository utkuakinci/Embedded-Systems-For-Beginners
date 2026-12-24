/*
 * DMA + ADC: sample a potentiometer and VREFINT 1000 times per second without the CPU.
 *
 *   TIM2 update (1 kHz) --TRGO--> ADC1 scans 2 channels --DMA request--> DMA2 Stream 0
 *                                 (A0, then VREFINT)                     writes into samples[]
 *
 *   - TIM2 starts one scan every millisecond (TRGO = update event, EXTSEL = 0110).
 *   - ADC1 converts channel 0 (A0 = PA0) and channel 17 (VREFINT) in scan mode.
 *   - DMA2 Stream 0, channel 0 (RM0390, Table 29) copies each result from ADC1_DR
 *     into samples[], in circular mode: after the last element it starts again at 0.
 *   - Half-transfer and transfer-complete interrupts say "this half is full".
 *     The main loop averages that half while the DMA fills the other one.
 *
 * Without DMA, the CPU would handle 2000 conversions per second. With DMA, it handles
 * 2000 / 64 = about 31 interrupts per second.
 *
 * The averages are printed on USART2 (ST-LINK virtual COM port, 115200 8N1) twice a second.
 *
 * Clocks: 16 MHz HSI. APB1 = APB2 = 16 MHz. ADC clock = 8 MHz.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)
#define RCC_APB2ENR     (*(volatile uint32_t *)0x40023844U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)

/* USART2: base 0x40004400 (RM0390, section 25.6) */
#define USART2_SR       (*(volatile uint32_t *)0x40004400U)
#define USART2_DR       (*(volatile uint32_t *)0x40004404U)
#define USART2_BRR      (*(volatile uint32_t *)0x40004408U)
#define USART2_CR1      (*(volatile uint32_t *)0x4000440CU)

/* TIM2: base 0x40000000 (RM0390, section 17.4) */
#define TIM2_CR1        (*(volatile uint32_t *)0x40000000U)
#define TIM2_CR2        (*(volatile uint32_t *)0x40000004U)  /* + 0x04: MMS selects TRGO */
#define TIM2_EGR        (*(volatile uint32_t *)0x40000014U)
#define TIM2_PSC        (*(volatile uint32_t *)0x40000028U)
#define TIM2_ARR        (*(volatile uint32_t *)0x4000002CU)

/* ADC1: base 0x40012000 (RM0390, section 13.13) */
#define ADC1_SR         (*(volatile uint32_t *)0x40012000U)
#define ADC1_CR1        (*(volatile uint32_t *)0x40012004U)
#define ADC1_CR2        (*(volatile uint32_t *)0x40012008U)
#define ADC1_SMPR1      (*(volatile uint32_t *)0x4001200CU)
#define ADC1_SMPR2      (*(volatile uint32_t *)0x40012010U)
#define ADC1_SQR1       (*(volatile uint32_t *)0x4001202CU)  /* + 0x2C: L = sequence length - 1 */
#define ADC1_SQR3       (*(volatile uint32_t *)0x40012034U)  /* + 0x34: SQ1 to SQ6 */
#define ADC1_DR_ADDRESS 0x4001204CU                          /* + 0x4C: the DMA reads from here */
#define ADC_CCR         (*(volatile uint32_t *)0x40012304U)

#define VREFIN_CAL      (*(const volatile uint16_t *)0x1FFF7A2AU)   /* DS10693, Table 84 */

/* DMA2: base 0x40026400 (RM0390, section 9.5). Stream x registers start at 0x10 + 0x18 * x. */
#define DMA2_LISR       (*(volatile uint32_t *)0x40026400U)  /* + 0x00: flags of streams 0-3 */
#define DMA2_LIFCR      (*(volatile uint32_t *)0x40026408U)  /* + 0x08: write 1 to clear them */
#define DMA2_S0CR       (*(volatile uint32_t *)0x40026410U)  /* + 0x10: configuration */
#define DMA2_S0NDTR     (*(volatile uint32_t *)0x40026414U)  /* + 0x14: number of data items */
#define DMA2_S0PAR      (*(volatile uint32_t *)0x40026418U)  /* + 0x18: peripheral address */
#define DMA2_S0M0AR     (*(volatile uint32_t *)0x4002641CU)  /* + 0x1C: memory address */

/* Stream 0 flags in DMA2_LISR (RM0390, 9.5.1). The same bits in DMA2_LIFCR clear them. */
#define S0_TEIF         (1U << 3)                /* transfer error */
#define S0_HTIF         (1U << 4)                /* half transfer */
#define S0_TCIF         (1U << 5)                /* transfer complete */

#define NVIC_ISER1      (*(volatile uint32_t *)0xE000E104U)
#define NVIC_IPR_BYTE(n) (*(volatile uint8_t *)(0xE000E400U + (n)))
#define DMA2_STREAM0_IRQn 56U                    /* RM0390, Table 38 */

#define POT_PIN         0U                       /* PA0 = A0 */
#define TX_PIN          2U
#define RX_PIN          3U
#define CH_POT          0U
#define CH_VREFINT      17U

/* 64 scans of 2 channels. Element 2n = A0, element 2n+1 = VREFINT. */
#define SCANS           64U
#define CHANNELS        2U
#define HALF_SCANS      (SCANS / 2U)

static volatile uint16_t samples[SCANS * CHANNELS];

/* Set by the interrupt, cleared by the main loop */
static volatile uint32_t ready_half;             /* 0 = first half is full, 1 = second half */
static volatile uint32_t ready;

/* Watch these in the debugger */
volatile uint32_t dma_interrupts;                /* about 31 per second */
volatile uint32_t blocks_missed;                 /* the main loop was too slow */
volatile uint32_t dma_errors;
volatile uint32_t adc_overruns;
volatile uint32_t pot_mv;
volatile uint32_t vdda_mv;

void DMA2_Stream0_IRQHandler(void)
{
    uint32_t flags = DMA2_LISR;

    if ((flags & S0_HTIF) != 0U)
    {
        DMA2_LIFCR = S0_HTIF;                    /* clear first, so a new event is not lost */
        if (ready != 0U)
        {
            blocks_missed++;
        }
        ready_half = 0U;                         /* the DMA now writes into the second half */
        ready = 1U;
        dma_interrupts++;
    }

    if ((flags & S0_TCIF) != 0U)
    {
        DMA2_LIFCR = S0_TCIF;
        if (ready != 0U)
        {
            blocks_missed++;
        }
        ready_half = 1U;                         /* the DMA has wrapped around to the first half */
        ready = 1U;
        dma_interrupts++;
    }

    if ((flags & S0_TEIF) != 0U)
    {
        DMA2_LIFCR = S0_TEIF;
        dma_errors++;
    }
}

static void uart_putc(char c)
{
    while ((USART2_SR & (1U << 7)) == 0U)        /* TXE */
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

static void uart_putu(uint32_t value)
{
    char digits[10];
    uint32_t n = 0U;

    do
    {
        digits[n++] = (char)('0' + (value % 10U));
        value /= 10U;
    } while (value != 0U);

    while (n > 0U)
    {
        uart_putc(digits[--n]);
    }
}

static void uart_init(void)
{
    GPIOA_MODER &= ~((3U << (TX_PIN * 2U)) | (3U << (RX_PIN * 2U)));
    GPIOA_MODER |=  (2U << (TX_PIN * 2U)) | (2U << (RX_PIN * 2U));
    GPIOA_AFRL  &= ~((0xFU << (TX_PIN * 4U)) | (0xFU << (RX_PIN * 4U)));
    GPIOA_AFRL  |=  (7U << (TX_PIN * 4U)) | (7U << (RX_PIN * 4U));   /* AF7 = USART2 */

    USART2_BRR = (8U << 4) | 11U;                /* 115200 baud at 16 MHz (07-uart-echo) */
    USART2_CR1 = (1U << 13) | (1U << 3) | (1U << 2);                  /* UE, TE, RE */
}

static void dma_init(void)
{
    DMA2_S0CR = 0U;                              /* EN = 0: the stream may be configured */
    while ((DMA2_S0CR & 1U) != 0U)
    {
    }
    DMA2_LIFCR = 0x3DU;                          /* clear all old stream 0 flags (bits 0, 2-5) */

    DMA2_S0PAR  = ADC1_DR_ADDRESS;               /* from: the ADC result register */
    DMA2_S0M0AR = (uint32_t)samples;             /* to: the array */
    DMA2_S0NDTR = SCANS * CHANNELS;              /* 128 half-words, then start again */

    DMA2_S0CR = (0U << 25)                       /* CHSEL = 0: ADC1 (RM0390, Table 29) */
              | (2U << 16)                       /* PL = high priority */
              | (1U << 13)                       /* MSIZE = 16 bits in memory */
              | (1U << 11)                       /* PSIZE = 16 bits from the peripheral */
              | (1U << 10)                       /* MINC: next array element each time */
              | (1U << 8)                        /* CIRC: circular mode */
              | (0U << 6)                        /* DIR = peripheral to memory */
              | (1U << 4)                        /* TCIE: interrupt when the array is full */
              | (1U << 3)                        /* HTIE: interrupt when half of it is full */
              | (1U << 2);                       /* TEIE: interrupt on a transfer error */
    /* PINC = 0: always read the same ADC1_DR. FIFO: direct mode (reset value of DMA_S0FCR). */

    DMA2_S0CR |= 1U;                             /* EN: the stream waits for ADC requests */

    NVIC_IPR_BYTE(DMA2_STREAM0_IRQn) = (uint8_t)(5U << 4);
    NVIC_ISER1 = (1U << (DMA2_STREAM0_IRQn - 32U));
}

static void adc_init(void)
{
    GPIOA_MODER |= (3U << (POT_PIN * 2U));       /* PA0: analog */
    ADC_CCR |= (1U << 23);                       /* TSVREFE: switch on VREFINT */

    ADC1_SMPR2 |= (7U << (CH_POT * 3U));                 /* 480 cycles */
    ADC1_SMPR1 |= (7U << ((CH_VREFINT - 10U) * 3U));     /* 480 cycles: 2 x 61.5 us per scan */

    ADC1_SQR1 = ((CHANNELS - 1U) << 20);         /* L = 1: two conversions per scan */
    ADC1_SQR3 = (CH_POT << 0)                    /* SQ1: A0 first */
              | (CH_VREFINT << 5);               /* SQ2: then VREFINT */

    ADC1_CR1 = (1U << 8);                        /* SCAN: convert the whole sequence */

    ADC1_CR2 = (1U << 28)                        /* EXTEN = 01: start on a rising trigger edge */
             | (6U << 24)                        /* EXTSEL = 0110: TIM2 TRGO */
             | (1U << 9)                         /* DDS: keep sending DMA requests (circular) */
             | (1U << 8)                         /* DMA: one request after each conversion */
             | (1U << 0);                        /* ADON */
}

/* After an overrun, the ADC stops sending DMA requests. Recovery (RM0390, 13.8.1):
   set the DMA up again, clear OVR, and let the next trigger start a new scan. */
static void adc_dma_restart(void)
{
    ADC1_CR2 &= ~(1U << 8);                      /* DMA bit off */
    dma_init();                                  /* NDTR and address back to the start */
    ready = 0U;
    ADC1_SR &= ~(1U << 5);                       /* clear OVR */
    ADC1_CR2 |= (1U << 8);                       /* DMA bit on: the next TIM2 trigger continues */
}

static void timer_init(void)
{
    TIM2_PSC = 16U - 1U;                         /* 16 MHz / 16 = 1 MHz */
    TIM2_ARR = 1000U - 1U;                       /* 1 MHz / 1000 = 1 kHz */
    TIM2_CR2 = (2U << 4);                        /* MMS = 010: TRGO on every update event */
    TIM2_EGR = 1U;                               /* UG: load PSC now */
    TIM2_CR1 = 1U;                               /* CEN: start, and with it the sampling */
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 22);       /* GPIOAEN, DMA2EN */
    RCC_APB1ENR |= (1U << 0) | (1U << 17);       /* TIM2EN, USART2EN */
    RCC_APB2ENR |= (1U << 8);                    /* ADC1EN */

    uart_init();
    uart_puts("\r\nDMA + ADC: 1000 scans per second, ~31 interrupts per second\r\n");

    dma_init();                                  /* the DMA must be ready before the first request */
    adc_init();
    timer_init();

    uint32_t blocks = 0U;

    while (1)
    {
        if (ready == 0U)
        {
            continue;                            /* a real program could sleep here (WFI) */
        }

        /* This half is ours for the next 32 ms, while the DMA fills the other one */
        const volatile uint16_t *block = &samples[ready_half * HALF_SCANS * CHANNELS];
        uint32_t pot_sum  = 0U;
        uint32_t vref_sum = 0U;

        for (uint32_t i = 0U; i < HALF_SCANS; i++)
        {
            pot_sum  += block[i * CHANNELS];
            vref_sum += block[i * CHANNELS + 1U];
        }
        ready = 0U;                              /* done with this half */

        uint32_t vref_avg = vref_sum / HALF_SCANS;
        if (vref_avg != 0U)
        {
            vdda_mv = (3300U * VREFIN_CAL) / vref_avg;
        }
        pot_mv = ((pot_sum / HALF_SCANS) * vdda_mv) / 4095U;

        if ((ADC1_SR & (1U << 5)) != 0U)         /* OVR: a result was overwritten before the DMA read it */
        {
            adc_overruns++;
            adc_dma_restart();
        }

        blocks++;
        if ((blocks % 16U) == 0U)                /* 16 x 32 ms = about twice a second */
        {
            uart_puts("A0 = ");
            uart_putu(pot_mv);
            uart_puts(" mV   VDDA = ");
            uart_putu(vdda_mv);
            uart_puts(" mV   DMA interrupts = ");
            uart_putu(dma_interrupts);
            uart_puts("   missed = ");
            uart_putu(blocks_missed);
            uart_puts("\r\n");
        }
    }
}
