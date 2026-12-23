/*
 * I2C1 controller driver. The reception sequences for 1, 2, and more bytes
 * follow RM0390, section 24.3.3 ("Closing the communication" and the
 * "2-byte reception" and "N > 2-byte reception" procedures).
 */

#include "i2c.h"

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)

#define GPIOB_MODER     (*(volatile uint32_t *)0x40020400U)
#define GPIOB_OTYPER    (*(volatile uint32_t *)0x40020404U)
#define GPIOB_PUPDR     (*(volatile uint32_t *)0x4002040CU)
#define GPIOB_AFRH      (*(volatile uint32_t *)0x40020424U)

#define I2C1_CR1        (*(volatile uint32_t *)0x40005400U)
#define I2C1_CR2        (*(volatile uint32_t *)0x40005404U)
#define I2C1_DR         (*(volatile uint32_t *)0x40005410U)
#define I2C1_SR1        (*(volatile uint32_t *)0x40005414U)
#define I2C1_SR2        (*(volatile uint32_t *)0x40005418U)
#define I2C1_CCR        (*(volatile uint32_t *)0x4000541CU)
#define I2C1_TRISE      (*(volatile uint32_t *)0x40005420U)

#define CR1_PE          (1U << 0)
#define CR1_START       (1U << 8)
#define CR1_STOP        (1U << 9)
#define CR1_ACK         (1U << 10)
#define CR1_POS         (1U << 11)
#define CR1_SWRST       (1U << 15)

#define SR1_SB          (1U << 0)
#define SR1_ADDR        (1U << 1)
#define SR1_BTF         (1U << 2)
#define SR1_RXNE        (1U << 6)
#define SR1_TXE         (1U << 7)
#define SR1_AF          (1U << 10)

#define SR2_BUSY        (1U << 1)

#define SCL_PIN         8U
#define SDA_PIN         9U
#define TIMEOUT         100000U              /* loop passes, a few milliseconds at 16 MHz */

/* Waits until `flag` is set in SR1. Stops early on a NACK. */
static i2c_status_t wait_sr1(uint32_t flag)
{
    for (uint32_t t = 0U; t < TIMEOUT; t++)
    {
        uint32_t status = I2C1_SR1;

        if ((status & flag) != 0U)
        {
            return I2C_OK;
        }
        if ((status & SR1_AF) != 0U)
        {
            I2C1_SR1 = ~SR1_AF;              /* cleared by writing 0 */
            return I2C_NACK;
        }
    }
    return I2C_TIMEOUT;
}

static void stop(void)
{
    I2C1_CR1 |= CR1_STOP;
    for (uint32_t t = 0U; (t < TIMEOUT) && ((I2C1_CR1 & CR1_STOP) != 0U); t++)
    {
    }                                        /* hardware clears STOP once it has been sent */
}

/* Sends START and the address byte, and waits for the ACK. Doesn't clear ADDR. */
static i2c_status_t start(uint8_t address, uint32_t read)
{
    if ((I2C1_SR2 & SR2_BUSY) != 0U)
    {
        return I2C_BUSY;
    }

    I2C1_CR1 |= CR1_START;
    i2c_status_t status = wait_sr1(SR1_SB);
    if (status != I2C_OK)
    {
        stop();
        return status;
    }

    I2C1_DR = ((uint32_t)address << 1) | read;   /* reading SR1, then writing DR clears SB */

    status = wait_sr1(SR1_ADDR);
    if (status != I2C_OK)
    {
        stop();
    }
    return status;
}

static void clear_addr(void)
{
    (void)I2C1_SR1;
    (void)I2C1_SR2;                          /* reading SR1, then SR2 clears ADDR */
}

void i2c_init(void)
{
    RCC_AHB1ENR |= (1U << 1);                /* GPIOBEN */
    RCC_APB1ENR |= (1U << 21);               /* I2C1EN */

    /* PB8, PB9: alternate function AF4, open-drain, internal pull-up (weak, add 4.7 kOhm for bare chips) */
    GPIOB_MODER  &= ~((3U << (SCL_PIN * 2U)) | (3U << (SDA_PIN * 2U)));
    GPIOB_MODER  |=  (2U << (SCL_PIN * 2U)) | (2U << (SDA_PIN * 2U));
    GPIOB_OTYPER |=  (1U << SCL_PIN) | (1U << SDA_PIN);
    GPIOB_PUPDR  &= ~((3U << (SCL_PIN * 2U)) | (3U << (SDA_PIN * 2U)));
    GPIOB_PUPDR  |=  (1U << (SCL_PIN * 2U)) | (1U << (SDA_PIN * 2U));
    GPIOB_AFRH   &= ~((0xFU << ((SCL_PIN - 8U) * 4U)) | (0xFU << ((SDA_PIN - 8U) * 4U)));
    GPIOB_AFRH   |=  (4U << ((SCL_PIN - 8U) * 4U)) | (4U << ((SDA_PIN - 8U) * 4U));

    I2C1_CR1 = CR1_SWRST;
    I2C1_CR1 = 0U;
    I2C1_CR2   = 16U;                        /* FREQ: APB1 clock in MHz */
    I2C1_CCR   = 80U;                        /* standard mode, 100 kHz */
    I2C1_TRISE = 17U;                        /* 1000 ns / 62.5 ns + 1 */
    I2C1_CR1   = CR1_PE;
}

i2c_status_t i2c_write(uint8_t address, const uint8_t *data, uint32_t length)
{
    i2c_status_t status = start(address, 0U);
    if (status != I2C_OK)
    {
        return status;
    }
    clear_addr();

    for (uint32_t i = 0U; i < length; i++)
    {
        status = wait_sr1(SR1_TXE);
        if (status != I2C_OK)
        {
            stop();
            return status;
        }
        I2C1_DR = data[i];
    }

    status = wait_sr1(SR1_BTF);              /* the last byte has left and was acknowledged */
    stop();
    return status;
}

i2c_status_t i2c_read(uint8_t address, uint8_t *data, uint32_t length)
{
    if (length == 0U)
    {
        return I2C_OK;
    }

    i2c_status_t status = start(address, 1U);
    if (status != I2C_OK)
    {
        return status;
    }

    if (length == 1U)
    {
        I2C1_CR1 &= ~CR1_ACK;                /* NACK the only byte: before ADDR is cleared */
        clear_addr();
        I2C1_CR1 |= CR1_STOP;
        status = wait_sr1(SR1_RXNE);
        data[0] = (uint8_t)I2C1_DR;
    }
    else if (length == 2U)
    {
        I2C1_CR1 &= ~CR1_ACK;
        I2C1_CR1 |= CR1_POS;                 /* the ACK bit applies to the next byte */
        clear_addr();
        status = wait_sr1(SR1_BTF);          /* byte 1 in DR, byte 2 in the shift register */
        I2C1_CR1 |= CR1_STOP;
        data[0] = (uint8_t)I2C1_DR;
        data[1] = (uint8_t)I2C1_DR;
        I2C1_CR1 &= ~CR1_POS;
    }
    else
    {
        uint32_t i = 0U;

        I2C1_CR1 |= CR1_ACK;
        clear_addr();

        while ((status == I2C_OK) && ((length - i) > 3U))
        {
            status = wait_sr1(SR1_RXNE);
            data[i++] = (uint8_t)I2C1_DR;
        }

        if (status == I2C_OK)
        {
            status = wait_sr1(SR1_BTF);      /* byte N-2 in DR, N-1 in the shift register */
        }
        I2C1_CR1 &= ~CR1_ACK;                /* NACK the last byte */
        data[i++] = (uint8_t)I2C1_DR;
        if (status == I2C_OK)
        {
            status = wait_sr1(SR1_BTF);      /* byte N-1 in DR, N in the shift register */
        }
        I2C1_CR1 |= CR1_STOP;
        data[i++] = (uint8_t)I2C1_DR;
        data[i]   = (uint8_t)I2C1_DR;
    }

    for (uint32_t t = 0U; (t < TIMEOUT) && ((I2C1_CR1 & CR1_STOP) != 0U); t++)
    {
    }
    return status;
}
