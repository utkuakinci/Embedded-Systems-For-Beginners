/*
 * HardFault: crash the CPU on purpose, then read the evidence.
 *
 * Type a digit in the serial terminal (115200 8N1, ST-LINK COM port):
 *   1  read from an address where there is no memory      -> bus fault, precise
 *   2  write to an address where there is no memory       -> bus fault, imprecise
 *   3  divide by zero (after switching on DIV_0_TRP)      -> usage fault
 *   4  call a function through a pointer without the Thumb bit -> usage fault
 *
 * The bus and usage fault handlers are not enabled (SHCSR), so every fault escalates to
 * a HardFault (HFSR.FORCED = 1). HardFault_Handler finds the stack frame that the CPU
 * saved on entry (PM0214, 2.3.7), and fault_report() prints:
 *   - the stacked PC: the address of the instruction that faulted (or near it)
 *   - the stacked LR: where the faulting function was called from
 *   - CFSR, HFSR, BFAR: what kind of fault it was, and for which address
 * Then LD2 blinks fast and the program stays there. Press reset to try another fault.
 *
 * Look the PC up with:  arm-none-eabi-addr2line -e build/hardfault.elf 0x08000xxx
 *
 * Clocks: 16 MHz HSI.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)
#define GPIOA_ODR       (*(volatile uint32_t *)0x40020014U)

#define USART2_SR       (*(volatile uint32_t *)0x40004400U)
#define USART2_DR       (*(volatile uint32_t *)0x40004404U)
#define USART2_BRR      (*(volatile uint32_t *)0x40004408U)
#define USART2_CR1      (*(volatile uint32_t *)0x4000440CU)

/* System control block, fault registers (PM0214, 4.4) */
#define SCB_CCR         (*(volatile uint32_t *)0xE000ED14U)  /* configuration and control */
#define SCB_CFSR        (*(volatile uint32_t *)0xE000ED28U)  /* configurable fault status: UFSR, BFSR, MMFSR */
#define SCB_HFSR        (*(volatile uint32_t *)0xE000ED2CU)  /* hard fault status */
#define SCB_MMFAR       (*(volatile uint32_t *)0xE000ED34U)  /* memory management fault address */
#define SCB_BFAR        (*(volatile uint32_t *)0xE000ED38U)  /* bus fault address */
#define CCR_DIV_0_TRP   (1U << 4)

/* Nothing answers here: "Reserved, 0x2003 0000 - 0x3FFF FFFF" in RM0390, Figure 2 */
#define NO_MEMORY       0x30000000U

#define LD2_PIN         5U
#define TX_PIN          2U
#define RX_PIN          3U

/* The evidence, also for the debugger: add "crash" to the Expressions view */
typedef struct
{
    uint32_t r0, r1, r2, r3, r12, lr, pc, xpsr;  /* the stack frame, in this order (PM0214, 2.3.7) */
    uint32_t cfsr, hfsr, mmfar, bfar;
} crash_t;

volatile crash_t crash;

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

static void uart_puthex(uint32_t value)
{
    uart_puts("0x");
    for (int32_t shift = 28; shift >= 0; shift -= 4)
    {
        uint32_t digit = (value >> shift) & 0xFU;
        uart_putc((char)((digit < 10U) ? ('0' + digit) : ('A' + digit - 10U)));
    }
}

static void print_reg(const char *name, uint32_t value)
{
    uart_puts(name);
    uart_puthex(value);
    uart_puts("\r\n");
}

static char uart_getc(void)
{
    while ((USART2_SR & (1U << 5)) == 0U)    /* RXNE */
    {
    }
    return (char)USART2_DR;
}

static void uart_init(void)
{
    GPIOA_MODER &= ~((3U << (TX_PIN * 2U)) | (3U << (RX_PIN * 2U)));
    GPIOA_MODER |=  (2U << (TX_PIN * 2U)) | (2U << (RX_PIN * 2U));
    GPIOA_AFRL  &= ~((0xFU << (TX_PIN * 4U)) | (0xFU << (RX_PIN * 4U)));
    GPIOA_AFRL  |=  (7U << (TX_PIN * 4U)) | (7U << (RX_PIN * 4U));
    USART2_BRR = (8U << 4) | 11U;            /* 115200 baud at 16 MHz */
    USART2_CR1 = (1U << 13) | (1U << 3) | (1U << 2);   /* UE, TE, RE */
}

/* ---------- The fault handler ---------- */

/*
 * The CPU pushed r0-r3, r12, lr, pc and xpsr on the stack that was in use.
 * Bit 2 of LR (EXC_RETURN) says which one: 0 = MSP, 1 = PSP (PM0214, Table 18).
 * This example never uses the PSP, but FreeRTOS tasks do.
 * "naked": no compiler-generated code before the asm, so the registers are untouched.
 */
__attribute__((naked)) void HardFault_Handler(void)
{
    __asm volatile ("tst   lr, #4        \n"
                    "ite   eq            \n"
                    "mrseq r0, msp       \n"
                    "mrsne r0, psp       \n"
                    "b     fault_report  \n");   /* r0 = address of the frame = first argument */
}

void fault_report(const uint32_t *frame)
{
    crash.r0    = frame[0];
    crash.r1    = frame[1];
    crash.r2    = frame[2];
    crash.r3    = frame[3];
    crash.r12   = frame[4];
    crash.lr    = frame[5];
    crash.pc    = frame[6];
    crash.xpsr  = frame[7];
    crash.cfsr  = SCB_CFSR;
    crash.hfsr  = SCB_HFSR;
    crash.mmfar = SCB_MMFAR;
    crash.bfar  = SCB_BFAR;

    uart_puts("\r\n*** HardFault ***\r\n");
    print_reg("PC    = ", crash.pc);
    print_reg("LR    = ", crash.lr);
    print_reg("CFSR  = ", crash.cfsr);
    print_reg("HFSR  = ", crash.hfsr);

    uint32_t cfsr = crash.cfsr;
    if ((cfsr & (1U << 15)) != 0U)           /* BFARVALID */
    {
        print_reg("BFAR  = ", crash.bfar);
    }
    if ((cfsr & (1U << 9)) != 0U)  { uart_puts("  bus fault, precise: PC is the faulting instruction\r\n"); }
    if ((cfsr & (1U << 10)) != 0U) { uart_puts("  bus fault, imprecise: PC is somewhere after the write\r\n"); }
    if ((cfsr & (1U << 25)) != 0U) { uart_puts("  usage fault: divide by zero\r\n"); }
    if ((cfsr & (1U << 17)) != 0U) { uart_puts("  usage fault: invalid state (Thumb bit missing)\r\n"); }
    if ((cfsr & (1U << 16)) != 0U) { uart_puts("  usage fault: undefined instruction\r\n"); }
    if ((crash.hfsr & (1U << 30)) != 0U)
    {
        uart_puts("  HFSR.FORCED: escalated from a bus, usage or memory fault\r\n");
    }
    uart_puts("Press reset (B2) to try again.\r\n");

    while (1)                                /* stay here: LD2 blinks fast = "crashed" */
    {
        GPIOA_ODR ^= (1U << LD2_PIN);
        for (volatile uint32_t i = 0U; i < 100000U; i++)
        {
        }
    }
}

/* ---------- The bugs ---------- */

static uint32_t bad_read(void)
{
    return *(volatile uint32_t *)NO_MEMORY;
}

static void bad_write(void)
{
    *(volatile uint32_t *)NO_MEMORY = 0x12345678U;
}

static volatile uint32_t divisor;            /* volatile: the compiler can't see that it is 0 */

static uint32_t divide(uint32_t value)
{
    SCB_CCR |= CCR_DIV_0_TRP;                /* without this, x / 0 silently gives 0 (PM0214, 4.4.7) */
    return value / divisor;
}

static void target(void)
{
    uart_puts("never printed\r\n");
}

static void bad_call(void)
{
    /* A Cortex-M only runs Thumb code: bit 0 of a branch address must be 1.
       Clearing it means "switch to ARM state", which this CPU can't do. */
    void (* volatile function)(void) = (void (*)(void))((uint32_t)&target & ~1U);   /* volatile: keep the bad pointer */
    function();
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0);                /* GPIOAEN */
    RCC_APB1ENR |= (1U << 17);               /* USART2EN */

    GPIOA_MODER &= ~(3U << (LD2_PIN * 2U));
    GPIOA_MODER |=  (1U << (LD2_PIN * 2U));

    uart_init();
    uart_puts("\r\nHardFault demo. Type a digit:\r\n"
              "  1 = read from no memory\r\n"
              "  2 = write to no memory\r\n"
              "  3 = divide by zero\r\n"
              "  4 = call without the Thumb bit\r\n");

    while (1)
    {
        char c = uart_getc();
        uint32_t result = 0U;

        switch (c)
        {
            case '1': result = bad_read();   break;
            case '2': bad_write();           break;
            case '3': result = divide(100U); break;
            case '4': bad_call();            break;
            default:  continue;
        }

        uart_puts("No fault? result = ");    /* reached only if the CPU did not fault */
        uart_puthex(result);
        uart_puts("\r\n");
    }
}
