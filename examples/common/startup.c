/*
 * Shared startup code for the STM32F446RE examples.
 *
 * Like examples/03-blink-bare-metal/startup.c, but with the full vector table:
 * 16 Cortex-M entries + 97 interrupts (RM0390, Table 38).
 *
 * Every handler is a weak alias of Default_Handler. An example that defines a
 * function with exactly the same name (for example EXTI15_10_IRQHandler)
 * replaces the weak one. Add new names here when an example needs them.
 */

#include <stdint.h>

extern uint32_t _estack;
extern uint32_t _sidata;
extern uint32_t _sdata;
extern uint32_t _edata;
extern uint32_t _sbss;
extern uint32_t _ebss;

/* C++: table of constructors for global objects (linker.ld). Empty in C programs. */
typedef void (*init_function_t)(void);
extern init_function_t __init_array_start[];
extern init_function_t __init_array_end[];

int main(void);

void Reset_Handler(void);
void Default_Handler(void);

#define WEAK_HANDLER(name) void name(void) __attribute__((weak, alias("Default_Handler")))

/* Cortex-M exceptions */
WEAK_HANDLER(NMI_Handler);
WEAK_HANDLER(HardFault_Handler);
WEAK_HANDLER(MemManage_Handler);
WEAK_HANDLER(BusFault_Handler);
WEAK_HANDLER(UsageFault_Handler);
WEAK_HANDLER(SVC_Handler);
WEAK_HANDLER(DebugMon_Handler);
WEAK_HANDLER(PendSV_Handler);
WEAK_HANDLER(SysTick_Handler);

/* STM32F446 interrupts used in this guide (position in Table 38) */
WEAK_HANDLER(RTC_WKUP_IRQHandler);    /*  3 */
WEAK_HANDLER(EXTI0_IRQHandler);       /*  6 */
WEAK_HANDLER(EXTI1_IRQHandler);       /*  7 */
WEAK_HANDLER(EXTI2_IRQHandler);       /*  8 */
WEAK_HANDLER(EXTI3_IRQHandler);       /*  9 */
WEAK_HANDLER(EXTI4_IRQHandler);       /* 10 */
WEAK_HANDLER(DMA1_Stream5_IRQHandler); /* 16 */
WEAK_HANDLER(DMA1_Stream6_IRQHandler); /* 17 */
WEAK_HANDLER(EXTI9_5_IRQHandler);     /* 23 */
WEAK_HANDLER(TIM2_IRQHandler);        /* 28 */
WEAK_HANDLER(TIM3_IRQHandler);        /* 29 */
WEAK_HANDLER(USART2_IRQHandler);      /* 38 */
WEAK_HANDLER(EXTI15_10_IRQHandler);   /* 40 */
WEAK_HANDLER(TIM6_DAC_IRQHandler);    /* 54 */
WEAK_HANDLER(DMA2_Stream0_IRQHandler); /* 56 */

#define IRQ(n)  (16 + (n))   /* vector table index of interrupt position n */

__attribute__((section(".isr_vector"), used))
static void (* const vector_table[16 + 97])(void) =
{
    [0]  = (void (*)(void))&_estack,
    [1]  = Reset_Handler,
    [2]  = NMI_Handler,
    [3]  = HardFault_Handler,
    [4]  = MemManage_Handler,
    [5]  = BusFault_Handler,
    [6]  = UsageFault_Handler,
    /* 7-10: reserved (0) */
    [11] = SVC_Handler,
    [12] = DebugMon_Handler,
    /* 13: reserved (0) */
    [14] = PendSV_Handler,
    [15] = SysTick_Handler,

    [IRQ(0)  ... IRQ(2)]  = Default_Handler,
    [IRQ(3)]              = RTC_WKUP_IRQHandler,
    [IRQ(4)  ... IRQ(5)]  = Default_Handler,
    [IRQ(6)]              = EXTI0_IRQHandler,
    [IRQ(7)]              = EXTI1_IRQHandler,
    [IRQ(8)]              = EXTI2_IRQHandler,
    [IRQ(9)]              = EXTI3_IRQHandler,
    [IRQ(10)]             = EXTI4_IRQHandler,
    [IRQ(11) ... IRQ(15)] = Default_Handler,
    [IRQ(16)]             = DMA1_Stream5_IRQHandler,
    [IRQ(17)]             = DMA1_Stream6_IRQHandler,
    [IRQ(18) ... IRQ(22)] = Default_Handler,
    [IRQ(23)]             = EXTI9_5_IRQHandler,
    [IRQ(24) ... IRQ(27)] = Default_Handler,
    [IRQ(28)]             = TIM2_IRQHandler,
    [IRQ(29)]             = TIM3_IRQHandler,
    [IRQ(30) ... IRQ(37)] = Default_Handler,
    [IRQ(38)]             = USART2_IRQHandler,
    [IRQ(39)]             = Default_Handler,
    [IRQ(40)]             = EXTI15_10_IRQHandler,
    [IRQ(41) ... IRQ(53)] = Default_Handler,
    [IRQ(54)]             = TIM6_DAC_IRQHandler,
    [IRQ(55)]             = Default_Handler,
    [IRQ(56)]             = DMA2_Stream0_IRQHandler,
    [IRQ(57) ... IRQ(96)] = Default_Handler,
};

void Reset_Handler(void)
{
#if defined(__ARM_FP)
    /* Built for the hardware FPU (-mfloat-abi=hard, as the FreeRTOS examples are):
       allow access to coprocessors CP10 and CP11, the FPU, before any FPU instruction.
       CPACR is at 0xE000ED88 (the same address FreeRTOS's ARM_CM4F port uses). */
    *(volatile uint32_t *)0xE000ED88U |= (0xFU << 20);
    __asm volatile ("dsb\n isb" ::: "memory");
#endif

    uint32_t *src = &_sidata;
    uint32_t *dst = &_sdata;

    while (dst < &_edata)            /* copy .data from flash to RAM */
    {
        *dst++ = *src++;
    }

    for (dst = &_sbss; dst < &_ebss; dst++)   /* clear .bss */
    {
        *dst = 0U;
    }

    /* Construct global C++ objects. Must come after .data and .bss are ready. */
    for (init_function_t *f = __init_array_start; f < __init_array_end; f++)
    {
        (*f)();
    }

    main();

    while (1)
    {
    }
}

void Default_Handler(void)
{
    /* An exception or interrupt without its own handler. Stop here for the debugger. */
    while (1)
    {
    }
}
