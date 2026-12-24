/*
 * GDB practice: a program with a hidden bug.
 *
 * It should blink LD2 every 500 ms. It doesn't: LD2 stays on (or off) and the board
 * looks frozen. The CPU is not frozen. Find out why with the debugger, without
 * reading the code too carefully first:
 *
 *   1. Pause the program. Where is it? What is settings.blink_ms?
 *   2. Restart, and set a watchpoint on settings.blink_ms ("watch settings.blink_ms").
 *   3. Continue. The debugger stops right after the line that changed it.
 *   4. Look at the call stack ("bt"): who called that function, with which text?
 *
 * The lesson (12-debugging/gdb.md) walks through it step by step.
 *
 * Clocks: 16 MHz HSI. SysTick counts milliseconds.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_ODR       (*(volatile uint32_t *)0x40020014U)

#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)

#define LD2_PIN         5U

/* A struct keeps the two fields next to each other in memory, in this order */
typedef struct
{
    char     name[8];                        /* a short device name */
    uint32_t blink_ms;                       /* the blink period */
} settings_t;

static settings_t settings = { "LED", 500U };

static volatile uint32_t milliseconds;
static uint32_t toggles;                     /* how often LD2 changed: watch it in the debugger */

void SysTick_Handler(void)
{
    milliseconds++;
}

/* Copies a text, including its final '\0'. Something is missing here. */
static void copy_text(char *destination, const char *source)
{
    uint32_t i = 0U;

    while (source[i] != '\0')
    {
        destination[i] = source[i];
        i++;
    }
    destination[i] = '\0';
}

static void set_name(const char *name)
{
    copy_text(settings.name, name);
}

static void wait_ms(uint32_t ms)
{
    uint32_t start = milliseconds;

    while ((milliseconds - start) < ms)
    {
    }
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 0);                /* GPIOAEN */
    GPIOA_MODER &= ~(3U << (LD2_PIN * 2U));
    GPIOA_MODER |=  (1U << (LD2_PIN * 2U));

    SYST_RVR = 16000U - 1U;                  /* 1 ms */
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 1) | (1U << 0);

    set_name("LD2");
    set_name("NUCLEO-F446");                 /* 11 characters + '\0' */

    while (1)
    {
        GPIOA_ODR ^= (1U << LD2_PIN);
        toggles++;
        wait_ms(settings.blink_ms);
    }
}
