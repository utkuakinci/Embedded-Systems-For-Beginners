/*
 * Erase and program the STM32F446's internal flash (RM0390, section 3.5).
 */

#ifndef FLASH_H
#define FLASH_H

#include <stdint.h>

void flash_unlock(void);
void flash_lock(void);

/* Return the sector that contains the address, or -1 if it isn't in main flash */
int32_t flash_sector_of(uint32_t address);

/* Each returns 0 on success, or the error bits of FLASH_SR */
uint32_t flash_erase_sector(uint32_t sector);
uint32_t flash_program_word(uint32_t address, uint32_t value);

#endif
