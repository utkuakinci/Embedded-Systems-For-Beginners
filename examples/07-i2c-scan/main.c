/*
 * I2C: scan the bus and report every address that answers.
 *
 *   - I2C1 on PB8 (SCL, D15) and PB9 (SDA, D14), 100 kHz standard mode
 *   - For every address from 0x08 to 0x77: START, address + write bit, then look
 *     whether a device pulls SDA low (ACK) or nobody does (NACK), then STOP.
 *   - The results go to the serial terminal through USART2 at 115200 baud,
 *     the same way as in the UART echo example.
 *
 * The scan runs once after reset, and again every time you press B1.
 *
 * Clocks: 16 MHz HSI, APB1 = 16 MHz.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)

#define GPIOB_MODER     (*(volatile uint32_t *)0x40020400U)
#define GPIOB_OTYPER    (*(volatile uint32_t *)0x40020404U)
#define GPIOB_PUPDR     (*(volatile uint32_t *)0x4002040CU)
#define GPIOB_AFRH      (*(volatile uint32_t *)0x40020424U)

#define GPIOC_IDR       (*(volatile uint32_t *)0x40020810U)

#define USART2_SR       (*(volatile uint32_t *)0x40004400U)
#define USART2_DR       (*(volatile uint32_t *)0x40004404U)
#define USART2_BRR      (*(volatile uint32_t *)0x40004408U)
#define USART2_CR1      (*(volatile uint32_t *)0x4000440CU)

/* I2C1: base 0x40005400 (RM0390, section 24.6) */
#define I2C1_CR1        (*(volatile uint32_t *)0x40005400U)  /* + 0x00 control 1 */
#define I2C1_CR2        (*(volatile uint32_t *)0x40005404U)  /* + 0x04 control 2 */
#define I2C1_DR         (*(volatile uint32_t *)0x40005410U)  /* + 0x10 data */
#define I2C1_SR1        (*(volatile uint32_t *)0x40005414U)  /* + 0x14 status 1 */
#define I2C1_SR2        (*(volatile uint32_t *)0x40005418U)  /* + 0x18 status 2 */
#define I2C1_CCR        (*(volatile uint32_t *)0x4000541CU)  /* + 0x1C clock control */
#define I2C1_TRISE      (*(volatile uint32_t *)0x40005420U)  /* + 0x20 rise time */

#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)

#define CR1_PE          (1U << 0)
#define CR1_START       (1U << 8)
#define CR1_STOP        (1U << 9)
#define CR1_SWRST       (1U << 15)
#define SR1_SB          (1U << 0)            /* START condition sent */
#define SR1_ADDR        (1U << 1)            /* address sent and acknowledged */
#define SR1_AF          (1U << 10)           /* acknowledge failure: NACK */
#define SR2_BUSY        (1U << 1)

#define SCL_PIN         8U                   /* PB8 = D15 */
#define SDA_PIN         9U                   /* PB9 = D14 */
#define B1_PIN          13U                  /* PC13 */

#define TIMEOUT         100000U              /* loop passes, a few milliseconds */

/* Watch these in the debugger */
volatile uint8_t  found[16];                 /* the first 16 addresses that answered */
volatile uint32_t device_count;
volatile uint32_t scans;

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
    uart_puts("0x");
    uart_putc(digits[value >> 4]);
    uart_putc(digits[value & 0x0FU]);
}

static void uart_putdec(uint32_t value)
{
    char text[10];
    uint32_t n = 0U;

    do
    {
        text[n++] = (char)('0' + (value % 10U));
        value /= 10U;
    } while (value != 0U);

    while (n > 0U)
    {
        uart_putc(text[--n]);
    }
}

/* ---- I2C ---- */

static void i2c_init(void)
{
    /* PB8, PB9: alternate function AF4, open-drain, internal pull-up */
    GPIOB_MODER  &= ~((3U << (SCL_PIN * 2U)) | (3U << (SDA_PIN * 2U)));
    GPIOB_MODER  |=  (2U << (SCL_PIN * 2U)) | (2U << (SDA_PIN * 2U));
    GPIOB_OTYPER |=  (1U << SCL_PIN) | (1U << SDA_PIN);
    GPIOB_PUPDR  &= ~((3U << (SCL_PIN * 2U)) | (3U << (SDA_PIN * 2U)));
    GPIOB_PUPDR  |=  (1U << (SCL_PIN * 2U)) | (1U << (SDA_PIN * 2U));
    GPIOB_AFRH   &= ~((0xFU << ((SCL_PIN - 8U) * 4U)) | (0xFU << ((SDA_PIN - 8U) * 4U)));
    GPIOB_AFRH   |=  (4U << ((SCL_PIN - 8U) * 4U)) | (4U << ((SDA_PIN - 8U) * 4U));

    I2C1_CR1 = CR1_SWRST;                    /* start from a clean state */
    I2C1_CR1 = 0U;

    I2C1_CR2   = 16U;                        /* FREQ: APB1 clock in MHz */
    I2C1_CCR   = 80U;                        /* standard mode: high = low = 80 x 62.5 ns = 5 us -> 100 kHz */
    I2C1_TRISE = 17U;                        /* 1000 ns maximum rise time / 62.5 ns + 1 */
    I2C1_CR1   = CR1_PE;                     /* I2C on */
}

/* Returns 1 if a device acknowledged the address, 0 if not */
static uint32_t i2c_probe(uint8_t address)
{
    uint32_t acknowledged = 0U;
    uint32_t t;

    I2C1_CR1 |= CR1_START;
    for (t = 0U; (t < TIMEOUT) && ((I2C1_SR1 & SR1_SB) == 0U); t++)
    {
    }

    if (t < TIMEOUT)
    {
        I2C1_DR = (uint32_t)address << 1;    /* 7-bit address + 0 = write; reading SR1, then writing DR clears SB */

        for (t = 0U; t < TIMEOUT; t++)
        {
            uint32_t status = I2C1_SR1;

            if ((status & SR1_ADDR) != 0U)   /* ACK: someone is there */
            {
                (void)I2C1_SR2;              /* reading SR1, then SR2 clears ADDR */
                acknowledged = 1U;
                break;
            }
            if ((status & SR1_AF) != 0U)     /* NACK: nobody answered */
            {
                I2C1_SR1 = ~SR1_AF;          /* cleared by writing 0 */
                break;
            }
        }
    }

    I2C1_CR1 |= CR1_STOP;
    for (t = 0U; (t < TIMEOUT) && ((I2C1_CR1 & CR1_STOP) != 0U); t++)
    {
    }                                        /* hardware clears STOP once it has been sent */

    return acknowledged;
}

static void i2c_scan(void)
{
    scans++;
    device_count = 0U;
    uart_puts("\r\nScanning I2C1 (SCL = D15, SDA = D14)...\r\n");

    if ((I2C1_SR2 & SR2_BUSY) != 0U)
    {
        uart_puts("The bus is busy: SDA or SCL is held low. Check the wiring and the pull-up resistors.\r\n");
        return;
    }

    for (uint8_t address = 0x08U; address <= 0x77U; address++)
    {
        if (i2c_probe(address) != 0U)
        {
            if (device_count < 16U)
            {
                found[device_count] = address;
            }
            device_count++;

            uart_puts("  found a device at ");
            uart_puthex8(address);
            uart_puts("\r\n");
        }
    }

    uart_putdec(device_count);
    uart_puts(" device(s) found. Press B1 to scan again.\r\n");
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 1) | (1U << 2);   /* GPIOAEN, GPIOBEN, GPIOCEN */
    RCC_APB1ENR |= (1U << 17) | (1U << 21);             /* USART2EN, I2C1EN */

    SYST_RVR = 16000U - 1U;                  /* 1 ms at 16 MHz */
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 0);

    uart_init();
    i2c_init();
    delay_ms(10U);                           /* give the devices on the bus time to power up */

    i2c_scan();

    uint32_t was_pressed = 0U;

    while (1)
    {
        uint32_t pressed = ((GPIOC_IDR & (1U << B1_PIN)) == 0U) ? 1U : 0U;   /* B1 pulls PC13 low */

        if ((pressed != 0U) && (was_pressed == 0U))
        {
            i2c_scan();
        }
        was_pressed = pressed;
        delay_ms(20U);                       /* also enough to skip the bounce */
    }
}
