/*
 * Linker script of the application: the shared linker script (common/linker.ld), but the
 * application starts at 0x08008000, flash sector 2 (RM0390, Table 4), behind the bootloader.
 * Its vector table is the first thing there, so the bootloader finds the initial stack
 * pointer at 0x08008000 and the address of Reset_Handler at 0x08008004.
 */

ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08008000, LENGTH = 480K    /* sectors 2 to 7 */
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
