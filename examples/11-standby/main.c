/*
 * Low power: Standby mode, and what survives it.
 *
 *   Standby is the deepest mode: the 1.2 V domain is switched off. SRAM and all registers
 *   are lost, except the backup domain (RTC and its backup registers) and PWR_CSR.
 *   Waking up is a reset: the program starts again at Reset_Handler (RM0390, 5.3.6).
 *
 *   After each start, the program prints:
 *     - why it started: PWR_CSR.SBF = 1 means "I was in Standby mode"
 *     - a counter in the RTC backup register RTC_BKP0R, which survives Standby
 *     - a counter in normal RAM, which does not (it is always 1)
 *   LD2 is on for 2 s, then the board goes to Standby for about 10 s.
 *
 *   Wakeup sources:
 *     - the RTC wakeup timer, clocked by the LSI (about 10 s, see 11-sleep-stop)
 *     - a rising edge on a wakeup pin: releasing B1 (PC13), or connecting A0 (PA0) to 3V3.
 *       DS10693 (Table 10) calls PA0 WKUP0 and PC13 WKUP1, while RM0390 (5.4.2) calls the
 *       enable bits EWUP1 and EWUP2. The program sets both bits, so both pins work.
 *     - the reset button B2
 *
 * Clocks: 16 MHz HSI.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)
#define RCC_BDCR        (*(volatile uint32_t *)0x40023870U)
#define RCC_CSR         (*(volatile uint32_t *)0x40023874U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)
#define GPIOA_BSRR      (*(volatile uint32_t *)0x40020018U)

#define USART2_SR       (*(volatile uint32_t *)0x40004400U)
#define USART2_DR       (*(volatile uint32_t *)0x40004404U)
#define USART2_BRR      (*(volatile uint32_t *)0x40004408U)
#define USART2_CR1      (*(volatile uint32_t *)0x4000440CU)

/* PWR: base 0x40007000 (RM0390, section 5.4) */
#define PWR_CR          (*(volatile uint32_t *)0x40007000U)
#define PWR_CSR         (*(volatile uint32_t *)0x40007004U)
#define PWR_CR_PDDS     (1U << 1)                /* deepsleep = Standby */
#define PWR_CR_CWUF     (1U << 2)                /* clear WUF */
#define PWR_CR_CSBF     (1U << 3)                /* clear SBF */
#define PWR_CR_DBP      (1U << 8)
#define PWR_CSR_WUF     (1U << 0)                /* a wakeup event happened */
#define PWR_CSR_SBF     (1U << 1)                /* the MCU was in Standby mode */
#define PWR_CSR_EWUP2   (1U << 7)
#define PWR_CSR_EWUP1   (1U << 8)

/* RTC: base 0x40002800 (RM0390, section 22.6) */
#define RTC_CR          (*(volatile uint32_t *)0x40002808U)
#define RTC_ISR         (*(volatile uint32_t *)0x4000280CU)
#define RTC_WUTR        (*(volatile uint32_t *)0x40002814U)
#define RTC_WPR         (*(volatile uint32_t *)0x40002824U)
#define RTC_BKP0R       (*(volatile uint32_t *)0x40002850U)  /* + 0x50: first of 20 backup registers */
#define RTC_ISR_WUTWF   (1U << 2)
#define RTC_ISR_INIT    (1U << 7)
#define RTC_ISR_WUTF    (1U << 10)

#define SCB_SCR         (*(volatile uint32_t *)0xE000ED10U)  /* PM0214, 4.4.6 */
#define SCR_SLEEPDEEP   (1U << 2)
#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)

#define LD2_PIN         5U
#define TX_PIN          2U
#define RX_PIN          3U

#define WAKEUP_COUNTS   20000U                   /* LSI / 16 = about 2000 Hz: about 10 s */

/* In normal RAM: .bss is cleared at every start, also after Standby */
static uint32_t ram_count;

static void delay_ms(uint32_t ms)
{
    SYST_RVR = 16000U - 1U;
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 0);
    while (ms > 0U)
    {
        if ((SYST_CSR & (1U << 16)) != 0U)
        {
            ms--;
        }
    }
    SYST_CSR = 0U;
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

static void uart_init(void)
{
    GPIOA_MODER &= ~((3U << (TX_PIN * 2U)) | (3U << (RX_PIN * 2U)));
    GPIOA_MODER |=  (2U << (TX_PIN * 2U)) | (2U << (RX_PIN * 2U));
    GPIOA_AFRL  &= ~((0xFU << (TX_PIN * 4U)) | (0xFU << (RX_PIN * 4U)));
    GPIOA_AFRL  |=  (7U << (TX_PIN * 4U)) | (7U << (RX_PIN * 4U));
    USART2_BRR = (8U << 4) | 11U;
    USART2_CR1 = (1U << 13) | (1U << 3);         /* UE, TE */
}

static void rtc_clock_init(void)
{
    RCC_CSR |= (1U << 0);                        /* LSION: the LSI is off again after every reset */
    while ((RCC_CSR & (1U << 1)) == 0U)
    {
    }

    if ((RCC_BDCR & (3U << 8)) != (2U << 8))     /* first start after power-on: choose the LSI */
    {
        RCC_BDCR |=  (1U << 16);                 /* BDRST: also clears the backup registers */
        RCC_BDCR &= ~(1U << 16);
        RCC_BDCR |=  (2U << 8);                  /* RTCSEL = LSI */
    }
    RCC_BDCR |= (1U << 15);                      /* RTCEN */
}

static void rtc_wakeup_start(void)
{
    RTC_WPR = 0xCAU;
    RTC_WPR = 0x53U;

    RTC_CR &= ~((1U << 10) | (1U << 14));        /* WUTE = 0, WUTIE = 0 */
    while ((RTC_ISR & RTC_ISR_WUTWF) == 0U)
    {
    }
    RTC_WUTR = WAKEUP_COUNTS - 1U;
    RTC_ISR = (~(RTC_ISR_WUTF | RTC_ISR_INIT) & 0x0000FFFFU) | (RTC_ISR & RTC_ISR_INIT);  /* clear WUTF */
    RTC_CR = (RTC_CR & ~7U)                      /* WUCKSEL = 000: RTCCLK / 16 */
           | (1U << 14)                          /* WUTIE: needed to leave a low-power mode (RM0390, 22.3.5) */
           | (1U << 10);                         /* WUTE */

    RTC_WPR = 0xFFU;
}

static void enter_standby(void)
{
    while ((USART2_SR & (1U << 6)) == 0U)        /* TC: let the last character leave */
    {
    }

    /* Enabling a wakeup pin while it is already high counts as a wakeup event (RM0390, 5.4.2).
       PC13 is high whenever B1 is not pressed. So: enable the pins first, then clear WUF. */
    PWR_CSR |= PWR_CSR_EWUP1 | PWR_CSR_EWUP2;    /* the pins become inputs with pull-down */

    rtc_wakeup_start();

    PWR_CR |= PWR_CR_CWUF;                       /* Table 19: WUF must be 0 */
    PWR_CR |= PWR_CR_PDDS;                       /* deepsleep means Standby, not Stop */
    SCB_SCR |= SCR_SLEEPDEEP;

    __asm volatile ("dsb");
    __asm volatile ("wfi");

    /* Never reached: waking up from Standby is a reset */
    while (1)
    {
    }
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0);                    /* GPIOAEN */
    RCC_APB1ENR |= (1U << 17) | (1U << 28);      /* USART2EN, PWREN */

    GPIOA_MODER &= ~(3U << (LD2_PIN * 2U));
    GPIOA_MODER |=  (1U << (LD2_PIN * 2U));

    uart_init();

    uint32_t from_standby = PWR_CSR & PWR_CSR_SBF;
    PWR_CR |= PWR_CR_DBP;                        /* allow writes to the RTC and backup registers */
    PWR_CR |= PWR_CR_CSBF | PWR_CR_CWUF;         /* clear both flags for the next time */

    rtc_clock_init();

    uint32_t backup_count = RTC_BKP0R + 1U;      /* backup registers need DBP, not the RTC key */
    RTC_BKP0R = backup_count;
    ram_count++;

    uart_puts(from_standby != 0U ? "\r\nStarted: woke up from Standby\r\n"
                                 : "\r\nStarted: power-on or reset button\r\n");
    uart_puts("  starts counted in RTC_BKP0R: ");
    uart_putu(backup_count);
    uart_puts("\r\n  starts counted in RAM:       ");
    uart_putu(ram_count);
    uart_puts("\r\n");

    GPIOA_BSRR = (1U << LD2_PIN);
    delay_ms(2000U);
    GPIOA_BSRR = (1U << (LD2_PIN + 16U));

    uart_puts("Standby for about 10 s. Press and release B1 to wake up sooner.\r\n");
    enter_standby();
}
