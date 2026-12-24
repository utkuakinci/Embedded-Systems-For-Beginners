/*
 * Low power: Sleep and Stop mode, woken by the RTC wakeup timer and by the user button.
 *
 *   - The RTC wakeup timer, clocked by the LSI (about 32 kHz), wakes the MCU about every 2 s.
 *     It keeps running in Stop mode, when the 16 MHz HSI is off.
 *   - B1 (PC13, EXTI line 13) also wakes the MCU, and switches between Sleep and Stop mode.
 *   - After each wakeup, LD2 flashes for 50 ms and a line is printed on USART2:
 *       "wakeup 12 by RTC, now going to STOP"
 *
 *   Sleep mode: only the CPU clock stops. Any interrupt wakes it at once.
 *   Stop mode:  all clocks of the 1.2 V domain stop, HSI and PLL are off. SRAM and registers
 *               are kept. Only EXTI lines wake it: line 22 = RTC wakeup, line 13 = B1.
 *               (RM0390, 5.3.5)
 *
 * To measure the current, remove jumper JP6 (IDD) and connect an ammeter (UM1724, 7.8).
 *
 * The debugger loses the connection in Stop mode. Set KEEP_DEBUGGER to 1 to keep it
 * (DBGMCU_CR, RM0390 33.16.3), but then the current in Stop mode is much higher.
 *
 * Clocks: 16 MHz HSI. After Stop mode, the MCU always restarts on the HSI (RM0390, 5.3.5),
 * which is the clock this program uses anyway.
 */

#include <stdint.h>

#define KEEP_DEBUGGER   0

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)
#define RCC_APB2ENR     (*(volatile uint32_t *)0x40023844U)
#define RCC_BDCR        (*(volatile uint32_t *)0x40023870U)  /* + 0x70 backup domain control (RM0390, 6.3.20) */
#define RCC_CSR         (*(volatile uint32_t *)0x40023874U)  /* + 0x74 clock control and status (6.3.21) */

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)
#define GPIOA_BSRR      (*(volatile uint32_t *)0x40020018U)

#define USART2_SR       (*(volatile uint32_t *)0x40004400U)
#define USART2_DR       (*(volatile uint32_t *)0x40004404U)
#define USART2_BRR      (*(volatile uint32_t *)0x40004408U)
#define USART2_CR1      (*(volatile uint32_t *)0x4000440CU)

/* PWR: base 0x40007000 (RM0390, section 5.4) */
#define PWR_CR          (*(volatile uint32_t *)0x40007000U)
#define PWR_CR_LPDS     (1U << 0)                /* low-power regulator in Stop mode */
#define PWR_CR_PDDS     (1U << 1)                /* 1 = Standby instead of Stop */
#define PWR_CR_DBP      (1U << 8)                /* allow writes to the backup domain (RTC) */
#define PWR_CR_FPDS     (1U << 9)                /* flash power-down in Stop mode */

/* RTC: base 0x40002800 (RM0390, section 22.6) */
#define RTC_CR          (*(volatile uint32_t *)0x40002808U)  /* + 0x08 */
#define RTC_ISR         (*(volatile uint32_t *)0x4000280CU)  /* + 0x0C */
#define RTC_WUTR        (*(volatile uint32_t *)0x40002814U)  /* + 0x14 wakeup reload value */
#define RTC_WPR         (*(volatile uint32_t *)0x40002824U)  /* + 0x24 write protection */
#define RTC_ISR_WUTWF   (1U << 2)
#define RTC_ISR_INIT    (1U << 7)
#define RTC_ISR_WUTF    (1U << 10)

#define SYSCFG_EXTICR4  (*(volatile uint32_t *)0x40013814U)
#define EXTI_IMR        (*(volatile uint32_t *)0x40013C00U)
#define EXTI_RTSR       (*(volatile uint32_t *)0x40013C08U)
#define EXTI_FTSR       (*(volatile uint32_t *)0x40013C0CU)
#define EXTI_PR         (*(volatile uint32_t *)0x40013C14U)
#define EXTI_LINE_B1    (1U << 13)
#define EXTI_LINE_RTC   (1U << 22)               /* RTC wakeup (RM0390, 22.5) */

/* Cortex-M4 (PM0214, 4.4.6 and 4.5) */
#define SCB_SCR         (*(volatile uint32_t *)0xE000ED10U)
#define SCR_SLEEPDEEP   (1U << 2)
#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)

#define DBGMCU_CR       (*(volatile uint32_t *)0xE0042004U)

#define NVIC_ISER0      (*(volatile uint32_t *)0xE000E100U)
#define NVIC_ISER1      (*(volatile uint32_t *)0xE000E104U)
#define RTC_WKUP_IRQn   3U                       /* RM0390, Table 38 */
#define EXTI15_10_IRQn  40U

#define LD2_PIN         5U
#define TX_PIN          2U
#define RX_PIN          3U

/* LSI / 16 = about 2000 Hz (WUCKSEL = 000). 4000 counts = about 2 s.
   The LSI is not precise: 17 to 47 kHz (DS10693, Table 42), so 0.7 to 1.9 x that time. */
#define WAKEUP_COUNTS   4000U

enum mode { MODE_STOP, MODE_SLEEP };

static volatile uint32_t woken_by_rtc;
static volatile uint32_t woken_by_button;

/* Watch these in the debugger (with KEEP_DEBUGGER = 1) */
volatile uint32_t wakeups;

void RTC_WKUP_IRQHandler(void)
{
    /* Clear WUTF: write 0 to it, 1 to the other flags (no effect), keep INIT as it is */
    RTC_ISR = (~(RTC_ISR_WUTF | RTC_ISR_INIT) & 0x0000FFFFU) | (RTC_ISR & RTC_ISR_INIT);
    EXTI_PR = EXTI_LINE_RTC;
    woken_by_rtc = 1U;
}

void EXTI15_10_IRQHandler(void)
{
    if ((EXTI_PR & EXTI_LINE_B1) != 0U)
    {
        EXTI_PR = EXTI_LINE_B1;
        woken_by_button = 1U;
    }
}

static void delay_ms(uint32_t ms)
{
    SYST_RVR = 16000U - 1U;
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 0);            /* processor clock, on, no interrupt */
    while (ms > 0U)
    {
        if ((SYST_CSR & (1U << 16)) != 0U)
        {
            ms--;
        }
    }
    SYST_CSR = 0U;                               /* off: in Sleep mode it would not wake us anyway, but it costs power */
}

static void uart_putc(char c)
{
    while ((USART2_SR & (1U << 7)) == 0U)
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

static void uart_flush(void)
{
    while ((USART2_SR & (1U << 6)) == 0U)        /* TC: the last bit has left the pin */
    {
    }
}

static void uart_init(void)
{
    GPIOA_MODER &= ~((3U << (TX_PIN * 2U)) | (3U << (RX_PIN * 2U)));
    GPIOA_MODER |=  (2U << (TX_PIN * 2U)) | (2U << (RX_PIN * 2U));
    GPIOA_AFRL  &= ~((0xFU << (TX_PIN * 4U)) | (0xFU << (RX_PIN * 4U)));
    GPIOA_AFRL  |=  (7U << (TX_PIN * 4U)) | (7U << (RX_PIN * 4U));
    USART2_BRR = (8U << 4) | 11U;                /* 115200 baud at 16 MHz */
    USART2_CR1 = (1U << 13) | (1U << 3);         /* UE, TE */
}

static void rtc_wakeup_init(void)
{
    PWR_CR |= PWR_CR_DBP;                        /* the RTC is in the backup domain */

    RCC_CSR |= (1U << 0);                        /* LSION */
    while ((RCC_CSR & (1U << 1)) == 0U)          /* LSIRDY */
    {
    }

    /* RTCSEL can be changed only after a backup domain reset (RM0390, 6.3.20) */
    if ((RCC_BDCR & (3U << 8)) != (2U << 8))
    {
        RCC_BDCR |=  (1U << 16);                 /* BDRST */
        RCC_BDCR &= ~(1U << 16);
        RCC_BDCR |=  (2U << 8);                  /* RTCSEL = 10: LSI */
    }
    RCC_BDCR |= (1U << 15);                      /* RTCEN */

    RTC_WPR = 0xCAU;                             /* unlock the RTC registers (RM0390, 22.3.5) */
    RTC_WPR = 0x53U;

    RTC_CR &= ~(1U << 10);                       /* WUTE = 0 */
    while ((RTC_ISR & RTC_ISR_WUTWF) == 0U)      /* wait until WUTR may be written */
    {
    }
    RTC_WUTR = WAKEUP_COUNTS - 1U;
    RTC_CR = (RTC_CR & ~7U)                      /* WUCKSEL = 000: RTCCLK / 16 */
           | (1U << 14)                          /* WUTIE: wakeup interrupt */
           | (1U << 10);                         /* WUTE: start the wakeup timer */

    RTC_WPR = 0xFFU;                             /* any wrong key locks them again */

    EXTI_RTSR |= EXTI_LINE_RTC;                  /* the RTC wakeup is a rising edge on line 22 */
    EXTI_IMR  |= EXTI_LINE_RTC;
    NVIC_ISER0 = (1U << RTC_WKUP_IRQn);
}

static void button_init(void)
{
    SYSCFG_EXTICR4 = (SYSCFG_EXTICR4 & ~(0xFU << 4)) | (2U << 4);    /* line 13 = port C */
    EXTI_FTSR |= EXTI_LINE_B1;                   /* pressing B1 pulls PC13 low */
    EXTI_IMR  |= EXTI_LINE_B1;
    NVIC_ISER1 = (1U << (EXTI15_10_IRQn - 32U));
}

static void enter_low_power(enum mode mode)
{
    uart_flush();                                /* otherwise Stop mode cuts the last character */

    if (mode == MODE_STOP)
    {
        PWR_CR &= ~PWR_CR_PDDS;                  /* Stop, not Standby */
        PWR_CR |= PWR_CR_LPDS | PWR_CR_FPDS;     /* "STOP LP-FPD": lowest Stop current without under-drive (RM0390, Table 17) */
        SCB_SCR |= SCR_SLEEPDEEP;
    }
    else
    {
        SCB_SCR &= ~SCR_SLEEPDEEP;               /* Sleep mode */
    }

    __asm volatile ("dsb");
    __asm volatile ("wfi");                      /* sleep here until an interrupt arrives */

    SCB_SCR &= ~SCR_SLEEPDEEP;
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 2);        /* GPIOAEN, GPIOCEN */
    RCC_APB1ENR |= (1U << 17) | (1U << 28);      /* USART2EN, PWREN */
    RCC_APB2ENR |= (1U << 14);                   /* SYSCFGEN */

#if KEEP_DEBUGGER
    DBGMCU_CR |= (1U << 0) | (1U << 1);          /* DBG_SLEEP, DBG_STOP: keep the debug clocks running */
#endif

    GPIOA_MODER &= ~(3U << (LD2_PIN * 2U));
    GPIOA_MODER |=  (1U << (LD2_PIN * 2U));

    uart_init();
    button_init();
    rtc_wakeup_init();

    uart_puts("\r\nLow power: the RTC wakes the board about every 2 s. B1 = switch Sleep/Stop.\r\n");

    enum mode mode = MODE_STOP;

    while (1)
    {
        const char *source = (wakeups == 0U) ? "reset" : "?";

        if (woken_by_button != 0U)
        {
            delay_ms(50U);                       /* let the contact settle */
            woken_by_button = 0U;
            mode = (mode == MODE_STOP) ? MODE_SLEEP : MODE_STOP;
            source = "B1";
        }
        else if (woken_by_rtc != 0U)
        {
            source = "RTC";
        }
        woken_by_rtc = 0U;
        wakeups++;

        GPIOA_BSRR = (1U << LD2_PIN);            /* LD2 on while awake */
        uart_puts("wakeup ");
        uart_putu(wakeups);
        uart_puts(" by ");
        uart_puts(source);
        uart_puts(mode == MODE_STOP ? ", now going to STOP\r\n" : ", now going to SLEEP\r\n");
        delay_ms(50U);
        GPIOA_BSRR = (1U << (LD2_PIN + 16U));    /* LD2 off: the LED would use more than the MCU */

        enter_low_power(mode);
    }
}
