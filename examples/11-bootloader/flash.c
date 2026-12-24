/*
 * Erase and program the STM32F446's internal flash (RM0390, section 3.5).
 *
 * - Program size x32 (PSIZE = 10): allowed from 2.7 V to 3.6 V (RM0390, Table 6).
 *   The Nucleo runs the MCU at 3.3 V.
 * - While the flash is erased or programmed, the CPU can't read it, so code running from
 *   flash simply stalls until the operation has finished (RM0390, 3.5.1). Interrupts too.
 *   Erasing a 128 KB sector takes up to 2 s (DS10693, Table 48).
 */

#include "flash.h"

/* Flash interface: base 0x40023C00 (RM0390, section 3.8) */
#define FLASH_KEYR      (*(volatile uint32_t *)0x40023C04U)  /* + 0x04 */
#define FLASH_SR        (*(volatile uint32_t *)0x40023C0CU)  /* + 0x0C */
#define FLASH_CR        (*(volatile uint32_t *)0x40023C10U)  /* + 0x10 */

#define FLASH_KEY1      0x45670123U
#define FLASH_KEY2      0xCDEF89ABU

#define SR_EOP          (1U << 0)
#define SR_ERRORS       ((1U << 1) | (1U << 4) | (1U << 5) | (1U << 6) | (1U << 7))  /* OPERR, WRPERR, PGAERR, PGPERR, PGSERR */
#define SR_BSY          (1U << 16)

#define CR_PG           (1U << 0)
#define CR_SER          (1U << 1)
#define CR_SNB_MASK     (0xFU << 3)
#define CR_PSIZE_MASK   (3U << 8)
#define CR_PSIZE_X32    (2U << 8)
#define CR_STRT         (1U << 16)
#define CR_LOCK         (1U << 31)

/* Start addresses of sectors 0 to 7, and the end of flash (RM0390, Table 4) */
static const uint32_t sector_start[9] =
{
    0x08000000U, 0x08004000U, 0x08008000U, 0x0800C000U,   /* 4 x 16 KB */
    0x08010000U,                                          /* 64 KB */
    0x08020000U, 0x08040000U, 0x08060000U,                /* 3 x 128 KB */
    0x08080000U                                           /* end of the 512 KB */
};

void flash_unlock(void)
{
    if ((FLASH_CR & CR_LOCK) != 0U)
    {
        FLASH_KEYR = FLASH_KEY1;                 /* a wrong sequence locks FLASH_CR until the next reset */
        FLASH_KEYR = FLASH_KEY2;
    }
}

void flash_lock(void)
{
    FLASH_CR |= CR_LOCK;
}

int32_t flash_sector_of(uint32_t address)
{
    for (int32_t i = 0; i < 8; i++)
    {
        if ((address >= sector_start[i]) && (address < sector_start[i + 1]))
        {
            return i;
        }
    }
    return -1;
}

static uint32_t wait_until_done(void)
{
    while ((FLASH_SR & SR_BSY) != 0U)
    {
    }

    uint32_t errors = FLASH_SR & SR_ERRORS;
    FLASH_SR = errors | SR_EOP;                  /* the flags are cleared by writing 1 */
    return errors;
}

uint32_t flash_erase_sector(uint32_t sector)
{
    uint32_t errors = wait_until_done();         /* also clears old error flags */
    if (errors != 0U)
    {
        return errors;
    }

    FLASH_CR = (FLASH_CR & ~(CR_SNB_MASK | CR_PSIZE_MASK | CR_PG))
             | CR_PSIZE_X32 | CR_SER | (sector << 3);
    FLASH_CR |= CR_STRT;

    errors = wait_until_done();
    FLASH_CR &= ~(CR_SER | CR_SNB_MASK);
    return errors;
}

uint32_t flash_program_word(uint32_t address, uint32_t value)
{
    uint32_t errors = wait_until_done();
    if (errors != 0U)
    {
        return errors;
    }

    FLASH_CR = (FLASH_CR & ~(CR_PSIZE_MASK | CR_SER)) | CR_PSIZE_X32 | CR_PG;
    *(volatile uint32_t *)address = value;       /* a normal write starts the programming */

    errors = wait_until_done();
    FLASH_CR &= ~CR_PG;
    return errors;
}
