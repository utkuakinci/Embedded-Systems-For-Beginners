/*
 * Minimal startup code for the STM32F446RE, written in C.
 *
 * It contains:
 *   1. the vector table: the stack address and the handler addresses
 *   2. Reset_Handler: copies .data to RAM, clears .bss, then calls main()
 *
 * ST's generated projects use an assembly file (startup_stm32f446xx.s)
 * that does the same job and lists all 97 interrupt handlers.
 * This example only lists the 16 Cortex-M entries, because it uses no interrupts.
 */

#include <stdint.h>

/* Symbols defined in linker.ld. Only their addresses are meaningful. */
extern uint32_t _estack;
extern uint32_t _sidata;   /* start of the .data values in flash */
extern uint32_t _sdata;    /* start of .data in RAM */
extern uint32_t _edata;    /* end of .data in RAM */
extern uint32_t _sbss;     /* start of .bss */
extern uint32_t _ebss;     /* end of .bss */

int main(void);

void Reset_Handler(void);
void Default_Handler(void);

/* The vector table. linker.ld places the .isr_vector section at 0x08000000. */
__attribute__((section(".isr_vector"), used))
static void (* const vector_table[16])(void) =
{
    (void (*)(void))&_estack,  /* 0x00: initial stack pointer */
    Reset_Handler,             /* 0x04: reset */
    Default_Handler,           /* 0x08: NMI */
    Default_Handler,           /* 0x0C: HardFault */
    Default_Handler,           /* 0x10: MemManage */
    Default_Handler,           /* 0x14: BusFault */
    Default_Handler,           /* 0x18: UsageFault */
    0, 0, 0, 0,                /* 0x1C-0x28: reserved */
    Default_Handler,           /* 0x2C: SVCall */
    Default_Handler,           /* 0x30: DebugMonitor */
    0,                         /* 0x34: reserved */
    Default_Handler,           /* 0x38: PendSV */
    Default_Handler,           /* 0x3C: SysTick */
};

void Reset_Handler(void)
{
    uint32_t *src = &_sidata;
    uint32_t *dst = &_sdata;

    /* 1. Copy the initial values of .data from flash to RAM */
    while (dst < &_edata)
    {
        *dst++ = *src++;
    }

    /* 2. Fill .bss with zeros */
    for (dst = &_sbss; dst < &_ebss; dst++)
    {
        *dst = 0U;
    }

    /* 3. Start the program */
    main();

    /* main() should never return. If it does, stop here. */
    while (1)
    {
    }
}

void Default_Handler(void)
{
    /* An unexpected exception happened. Stop here, so the debugger can show it. */
    while (1)
    {
    }
}
