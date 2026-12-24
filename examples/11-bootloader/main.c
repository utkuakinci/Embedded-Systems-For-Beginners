/*
 * A small UART bootloader.
 *
 * Flash layout (RM0390, Table 4):
 *
 *   0x08000000  sectors 0-1   32 KB   this bootloader (bootloader.ld)
 *   0x08008000  sectors 2-7  480 KB   the application (../11-bootloader-app, app.ld)
 *
 * After every reset, the bootloader runs first:
 *   - B1 not pressed and a valid application present  ->  start the application at once
 *   - B1 held during reset, or no valid application   ->  stay here, LD2 on, and wait for
 *                                                          new firmware on USART2
 *
 * Protocol (tools/upload.py is the other side), 115200 8N1 through the ST-LINK COM port:
 *
 *   PC  -> board   "BOOT", size (4 bytes), CRC-32 (4 bytes)      little-endian, size % 4 == 0
 *   board -> PC    'R'  ready: the sectors are erased            or 'S' bad size, 'E' erase error
 *   PC  -> board   256 bytes of firmware (the last block may be shorter)
 *   board -> PC    'K'  programmed, send the next block          or 'P' program error, 'T' timeout
 *   ...
 *   board -> PC    'D'  done, CRC correct, starting the app      or 'C' CRC wrong, 'V' verify failed
 *
 * Surviving a failed update: the first word of the application (its initial stack pointer)
 * is programmed LAST, after the CRC has been checked. Until then it is 0xFFFFFFFF, which
 * app_is_valid() rejects. If the cable is pulled or the power fails halfway, the board
 * comes back into this bootloader instead of jumping into half a program.
 *
 * Clocks: 16 MHz HSI. No interrupts are used, so the application starts with a clean NVIC.
 */

#include <stdint.h>
#include "flash.h"

#define RCC_AHB1RSTR    (*(volatile uint32_t *)0x40023810U)  /* RM0390, 6.3.5 */
#define RCC_APB1RSTR    (*(volatile uint32_t *)0x40023820U)  /* RM0390, 6.3.8 */
#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)
#define GPIOA_BSRR      (*(volatile uint32_t *)0x40020018U)
#define GPIOC_IDR       (*(volatile uint32_t *)0x40020810U)

#define USART2_SR       (*(volatile uint32_t *)0x40004400U)
#define USART2_DR       (*(volatile uint32_t *)0x40004404U)
#define USART2_BRR      (*(volatile uint32_t *)0x40004408U)
#define USART2_CR1      (*(volatile uint32_t *)0x4000440CU)

#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)
#define SCB_VTOR        (*(volatile uint32_t *)0xE000ED08U)  /* vector table offset (PM0214, 4.4.4) */

#define LD2_PIN         5U
#define B1_PIN          13U
#define TX_PIN          2U
#define RX_PIN          3U

#define APP_ADDRESS     0x08008000U              /* sector 2 */
#define APP_MAX_SIZE    (480U * 1024U)           /* sectors 2 to 7 */
#define RAM_START       0x20000000U
#define RAM_END         0x20020000U              /* 128 KB */

#define MAGIC           0x544F4F42U              /* "BOOT" read as a little-endian word */
#define BLOCK_SIZE      256U
#define BYTE_TIMEOUT_MS 2000U

static uint8_t block[BLOCK_SIZE];                /* static: in .bss, not on the stack */

/* ---------- UART, polled ---------- */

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

static void uart_flush(void)
{
    while ((USART2_SR & (1U << 6)) == 0U)        /* TC */
    {
    }
}

/* Return the next byte (0-255), or -1 after timeout_ms without one */
static int32_t uart_getc(uint32_t timeout_ms)
{
    SYST_CVR = 0U;
    (void)SYST_CSR;                              /* reading clears COUNTFLAG */

    while (1)
    {
        uint32_t status = USART2_SR;
        if ((status & ((1U << 5) | (1U << 3))) != 0U)   /* RXNE or ORE */
        {
            return (int32_t)(USART2_DR & 0xFFU);
        }
        if ((SYST_CSR & (1U << 16)) != 0U)       /* one more millisecond */
        {
            if (--timeout_ms == 0U)
            {
                return -1;
            }
        }
    }
}

static int32_t uart_get_word(uint32_t *word)
{
    uint32_t value = 0U;
    for (uint32_t i = 0U; i < 4U; i++)
    {
        int32_t c = uart_getc(BYTE_TIMEOUT_MS);
        if (c < 0)
        {
            return -1;
        }
        value |= (uint32_t)c << (8U * i);        /* little-endian: lowest byte first */
    }
    *word = value;
    return 0;
}

static void uart_init(void)
{
    GPIOA_MODER &= ~((3U << (TX_PIN * 2U)) | (3U << (RX_PIN * 2U)));
    GPIOA_MODER |=  (2U << (TX_PIN * 2U)) | (2U << (RX_PIN * 2U));
    GPIOA_AFRL  &= ~((0xFU << (TX_PIN * 4U)) | (0xFU << (RX_PIN * 4U)));
    GPIOA_AFRL  |=  (7U << (TX_PIN * 4U)) | (7U << (RX_PIN * 4U));
    USART2_BRR = (8U << 4) | 11U;                /* 115200 baud at 16 MHz */
    USART2_CR1 = (1U << 13) | (1U << 3) | (1U << 2);   /* UE, TE, RE */
}

/* ---------- CRC-32, the same as zlib.crc32() in Python ---------- */

static uint32_t crc32_update(uint32_t crc, uint8_t byte)
{
    crc ^= byte;
    for (uint32_t bit = 0U; bit < 8U; bit++)
    {
        crc = ((crc & 1U) != 0U) ? ((crc >> 1) ^ 0xEDB88320U) : (crc >> 1);
    }
    return crc;
}

static uint32_t crc32_word(uint32_t crc, uint32_t word)
{
    for (uint32_t i = 0U; i < 4U; i++)
    {
        crc = crc32_update(crc, (uint8_t)(word >> (8U * i)));
    }
    return crc;
}

/* ---------- The application ---------- */

static int app_is_valid(void)
{
    uint32_t sp    = *(const volatile uint32_t *)APP_ADDRESS;
    uint32_t entry = *(const volatile uint32_t *)(APP_ADDRESS + 4U);

    return (sp > RAM_START) && (sp <= RAM_END) && ((sp & 3U) == 0U)       /* a stack in SRAM */
        && (entry > APP_ADDRESS) && (entry < (APP_ADDRESS + APP_MAX_SIZE))
        && ((entry & 1U) != 0U);                                           /* Thumb code */
}

static void start_app(void)
{
    uint32_t sp    = *(const volatile uint32_t *)APP_ADDRESS;
    uint32_t entry = *(const volatile uint32_t *)(APP_ADDRESS + 4U);

    /* Leave the hardware as a reset would: the application expects reset values */
    if ((USART2_CR1 & (1U << 13)) != 0U)         /* only if the UART was switched on (UE) */
    {
        uart_flush();
    }
    SYST_CSR = 0U;
    RCC_APB1RSTR |=  (1U << 17);                 /* reset USART2 */
    RCC_APB1RSTR &= ~(1U << 17);
    RCC_AHB1RSTR |=  (1U << 0) | (1U << 2);      /* reset GPIOA and GPIOC */
    RCC_AHB1RSTR &= ~((1U << 0) | (1U << 2));
    RCC_APB1ENR = 0U;
    RCC_AHB1ENR = 0U;                            /* reset values (RM0390, 6.3.10 and 6.3.13) */

    SCB_VTOR = APP_ADDRESS;                      /* interrupts now use the application's vector table */

    /* Load the application's stack pointer and jump to its Reset_Handler. One asm block,
       because the C code can't use the stack any more after "msr msp". */
    __asm volatile ("msr msp, %0\n"
                    "bx  %1\n"
                    :
                    : "r" (sp), "r" (entry)
                    : "memory");
    __builtin_unreachable();
}

/* ---------- The update ---------- */

static char receive_firmware(void)
{
    /* 1. Header: wait for "BOOT", ignoring anything else, then size and CRC */
    uint32_t window = 0U;
    while (window != MAGIC)
    {
        int32_t c = uart_getc(0xFFFFFFFFU);      /* wait as long as it takes */
        if (c >= 0)
        {
            window = (window >> 8) | ((uint32_t)c << 24);
        }
    }

    uint32_t size;
    uint32_t expected_crc;
    if ((uart_get_word(&size) != 0) || (uart_get_word(&expected_crc) != 0))
    {
        return 'T';
    }
    if ((size < 8U) || (size > APP_MAX_SIZE) || ((size % 4U) != 0U))
    {
        return 'S';
    }

    /* 2. Erase every sector the new application will use */
    flash_unlock();
    int32_t first = flash_sector_of(APP_ADDRESS);
    int32_t last  = flash_sector_of(APP_ADDRESS + size - 1U);
    for (int32_t s = first; s <= last; s++)
    {
        if (flash_erase_sector((uint32_t)s) != 0U)
        {
            flash_lock();
            return 'E';
        }
    }
    uart_putc('R');

    /* 3. Receive and program block by block. Keep the first word for the end. */
    uint32_t crc = 0xFFFFFFFFU;
    uint32_t first_word = 0xFFFFFFFFU;
    uint32_t offset = 0U;

    while (offset < size)
    {
        uint32_t length = size - offset;
        if (length > BLOCK_SIZE)
        {
            length = BLOCK_SIZE;
        }

        for (uint32_t i = 0U; i < length; i++)
        {
            int32_t c = uart_getc(BYTE_TIMEOUT_MS);
            if (c < 0)
            {
                flash_lock();
                return 'T';
            }
            block[i] = (uint8_t)c;
            crc = crc32_update(crc, (uint8_t)c);
        }

        for (uint32_t i = 0U; i < length; i += 4U)
        {
            uint32_t word = (uint32_t)block[i]
                          | ((uint32_t)block[i + 1U] << 8)
                          | ((uint32_t)block[i + 2U] << 16)
                          | ((uint32_t)block[i + 3U] << 24);

            if ((offset + i) == 0U)
            {
                first_word = word;               /* not yet: this word makes the app "valid" */
            }
            else if (flash_program_word(APP_ADDRESS + offset + i, word) != 0U)
            {
                flash_lock();
                return 'P';
            }
        }

        offset += length;
        uart_putc('K');
    }

    /* 4. Did everything arrive correctly? */
    if ((crc ^ 0xFFFFFFFFU) != expected_crc)
    {
        flash_lock();
        return 'C';
    }

    /* 5. Does the flash really contain it? Read it back, with first_word in place of word 0. */
    uint32_t check = crc32_word(0xFFFFFFFFU, first_word);
    for (uint32_t a = APP_ADDRESS + 4U; a < (APP_ADDRESS + size); a += 4U)
    {
        check = crc32_word(check, *(const volatile uint32_t *)a);
    }
    if ((check ^ 0xFFFFFFFFU) != expected_crc)
    {
        flash_lock();
        return 'V';
    }

    /* 6. Only now: the stack pointer word. From this moment the application is valid. */
    uint32_t errors = flash_program_word(APP_ADDRESS, first_word);
    flash_lock();
    return (errors == 0U) ? 'D' : 'P';
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 2);        /* GPIOAEN, GPIOCEN */
    RCC_APB1ENR |= (1U << 17);                   /* USART2EN */

    /* B1 pulls PC13 low while it is pressed (PC13 is an input after reset) */
    int button_held = ((GPIOC_IDR & (1U << B1_PIN)) == 0U);

    if (!button_held && app_is_valid())
    {
        start_app();                             /* the normal case: a few microseconds after reset */
    }

    GPIOA_MODER &= ~(3U << (LD2_PIN * 2U));
    GPIOA_MODER |=  (1U << (LD2_PIN * 2U));
    GPIOA_BSRR = (1U << LD2_PIN);                /* LD2 on: "the bootloader is waiting" */

    SYST_RVR = 16000U - 1U;                      /* 1 ms ticks for the timeouts (polled) */
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 0);

    uart_init();

    while (1)
    {
        uart_puts(app_is_valid() ? "\r\nbootloader: waiting for firmware (button held)\r\n"
                                 : "\r\nbootloader: no valid application, waiting for firmware\r\n");

        char result = receive_firmware();
        uart_putc(result);

        if (result == 'D')
        {
            uart_puts("\r\nbootloader: update done, starting the application\r\n");
            start_app();
        }
        uart_puts("\r\nbootloader: update failed, see the code above. try again.\r\n");
    }
}
