/*
 * Shared linker script for the STM32F446RE examples. Like 03-blink-bare-metal, plus
 * the .init_array and .ARM.exidx sections that C++ needs (module 09).
 * Flash: 512 KB at 0x08000000. SRAM: 128 KB (SRAM1 + SRAM2) at 0x20000000.
 */

ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 512K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
}

/* The stack starts at the end of RAM and grows down */
_estack = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
    /* The vector table must be first in flash */
    .isr_vector :
    {
        KEEP(*(.isr_vector))
    } > FLASH

    /* Program code and constants */
    .text :
    {
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > FLASH

    /* C++: unwinding tables, created by some library code even without exceptions */
    .ARM.exidx :
    {
        *(.ARM.exidx*)
    } > FLASH

    /* C++: constructors of global objects, called by Reset_Handler before main() */
    .init_array :
    {
        . = ALIGN(4);
        __init_array_start = .;
        KEEP(*(SORT(.init_array.*)))
        KEEP(*(.init_array))
        __init_array_end = .;
    } > FLASH

    /* Initialised variables: live in RAM, initial values stored in flash */
    _sidata = LOADADDR(.data);

    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH

    /* Zero-initialised variables: live in RAM, nothing stored in flash */
    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM
}
