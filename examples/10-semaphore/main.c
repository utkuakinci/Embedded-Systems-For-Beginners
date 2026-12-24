/*
 * FreeRTOS semaphores and task notifications: interrupts wake tasks.
 *
 *   B1 interrupt (EXTI15_10)  gives a binary semaphore. The button task, blocked on
 *                             it, wakes up, toggles LD2, and prints the press count.
 *   TIM2 interrupt, 10 Hz     sends a task notification to the timer task, which
 *                             toggles the external LED (PA6, D12) on every 5th one.
 *
 * Both handlers stay short: they only signal. The work happens in the tasks.
 * Output on USART2 (ST-LINK virtual COM port), 115200 baud.
 *
 * Clocks: 16 MHz HSI, timer clock 16 MHz. FreeRTOS tick: 1 ms.
 */

#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)
#define RCC_APB2ENR     (*(volatile uint32_t *)0x40023844U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)
#define GPIOA_ODR       (*(volatile uint32_t *)0x40020014U)
#define GPIOA_BSRR      (*(volatile uint32_t *)0x40020018U)
#define GPIOC_MODER     (*(volatile uint32_t *)0x40020800U)

#define SYSCFG_EXTICR4  (*(volatile uint32_t *)0x40013814U)
#define EXTI_IMR        (*(volatile uint32_t *)0x40013C00U)
#define EXTI_RTSR       (*(volatile uint32_t *)0x40013C08U)
#define EXTI_FTSR       (*(volatile uint32_t *)0x40013C0CU)
#define EXTI_PR         (*(volatile uint32_t *)0x40013C14U)

#define TIM2_CR1        (*(volatile uint32_t *)0x40000000U)
#define TIM2_DIER       (*(volatile uint32_t *)0x4000000CU)
#define TIM2_SR         (*(volatile uint32_t *)0x40000010U)
#define TIM2_EGR        (*(volatile uint32_t *)0x40000014U)
#define TIM2_PSC        (*(volatile uint32_t *)0x40000028U)
#define TIM2_ARR        (*(volatile uint32_t *)0x4000002CU)

#define USART2_SR       (*(volatile uint32_t *)0x40004400U)
#define USART2_DR       (*(volatile uint32_t *)0x40004404U)
#define USART2_BRR      (*(volatile uint32_t *)0x40004408U)
#define USART2_CR1      (*(volatile uint32_t *)0x4000440CU)

#define NVIC_ISER0      (*(volatile uint32_t *)0xE000E100U)
#define NVIC_ISER1      (*(volatile uint32_t *)0xE000E104U)
#define NVIC_IPR_BYTE(n) (*(volatile uint8_t *)(0xE000E400U + (n)))

#define TIM2_IRQn       28U
#define EXTI15_10_IRQn  40U
#define LD2_PIN         5U
#define EXT_LED_PIN     6U
#define B1_PIN          13U

static SemaphoreHandle_t button_semaphore;
static TaskHandle_t      timer_task_handle;

/* Watch these in the debugger */
volatile uint32_t button_interrupts;         /* includes the bounces */
volatile uint32_t presses;                   /* what the button task counted */
volatile uint32_t timer_wakeups;

/* ---- Interrupt handlers: signal, nothing else ---- */

void EXTI15_10_IRQHandler(void)
{
    if ((EXTI_PR & (1U << B1_PIN)) != 0U)
    {
        EXTI_PR = (1U << B1_PIN);            /* clear the pending bit (rc_w1) */
        button_interrupts++;

        BaseType_t woken = pdFALSE;
        xSemaphoreGiveFromISR(button_semaphore, &woken);   /* "the button was pressed" */
        portYIELD_FROM_ISR(woken);
    }
}

void TIM2_IRQHandler(void)
{
    if ((TIM2_SR & (1U << 0)) != 0U)         /* UIF */
    {
        TIM2_SR = ~(1U << 0);                /* clear UIF (rc_w0) */

        BaseType_t woken = pdFALSE;
        vTaskNotifyGiveFromISR(timer_task_handle, &woken); /* adds 1 to the task's notification value */
        portYIELD_FROM_ISR(woken);
    }
}

/* ---- UART output ---- */

static void uart_putc(char c)
{
    while ((USART2_SR & (1U << 7)) == 0U)    /* TXE */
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

static void uart_putdec(uint32_t value)
{
    char text[10];
    uint32_t n = 0U;

    do
    {
        text[n++] = (char)('0' + (value % 10U));
        value /= 10U;
    } while (value != 0U);

    while (n > 0U)
    {
        uart_putc(text[--n]);
    }
}

static void toggle(uint32_t pin)
{
    if ((GPIOA_ODR & (1U << pin)) != 0U)
    {
        GPIOA_BSRR = (1U << (pin + 16U));
    }
    else
    {
        GPIOA_BSRR = (1U << pin);
    }
}

/* ---- Tasks ---- */

static void button_task(void *parameter)
{
    (void)parameter;

    for (;;)
    {
        /* Blocked, using no CPU time, until the interrupt gives the semaphore */
        xSemaphoreTake(button_semaphore, portMAX_DELAY);

        presses++;
        toggle(LD2_PIN);
        uart_puts("B1 pressed, ");
        uart_putdec(presses);
        uart_puts(" times (");
        uart_putdec(button_interrupts);
        uart_puts(" interrupts, bounces included)\r\n");

        /* Debounce: wait until the contacts have settled, then throw away any
           "give" that the bounces caused in the meantime. */
        vTaskDelay(pdMS_TO_TICKS(50));
        xSemaphoreTake(button_semaphore, 0);
    }
}

static void timer_task(void *parameter)
{
    (void)parameter;

    for (;;)
    {
        /* Blocked until notified. pdTRUE: clear the count, so several notifications
           that arrived while the task was busy are handled in one go. */
        uint32_t pending = ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        timer_wakeups += pending;
        if ((timer_wakeups % 5U) < pending)  /* crossed a multiple of 5: every 500 ms */
        {
            toggle(EXT_LED_PIN);
        }
    }
}

/* ---- Setup ---- */

static void hardware_init(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 2);    /* GPIOAEN, GPIOCEN */
    RCC_APB1ENR |= (1U << 0) | (1U << 17);   /* TIM2EN, USART2EN */
    RCC_APB2ENR |= (1U << 14);               /* SYSCFGEN */

    GPIOA_MODER &= ~((3U << (LD2_PIN * 2U)) | (3U << (EXT_LED_PIN * 2U)));
    GPIOA_MODER |=  (1U << (LD2_PIN * 2U)) | (1U << (EXT_LED_PIN * 2U));
    GPIOC_MODER &= ~(3U << (B1_PIN * 2U));   /* PC13: input */

    GPIOA_MODER &= ~((3U << (2U * 2U)) | (3U << (3U * 2U)));
    GPIOA_MODER |=  (2U << (2U * 2U)) | (2U << (3U * 2U));
    GPIOA_AFRL  &= ~((0xFU << (2U * 4U)) | (0xFU << (3U * 4U)));
    GPIOA_AFRL  |=  (7U << (2U * 4U)) | (7U << (3U * 4U));
    USART2_BRR = (8U << 4) | 11U;                                     /* 115200 baud */
    USART2_CR1 = (1U << 13) | (1U << 3) | (1U << 2);                  /* UE, TE, RE */

    /* B1: EXTI line 13 on port C, falling edge */
    SYSCFG_EXTICR4 &= ~(0xFU << 4);
    SYSCFG_EXTICR4 |=  (0x2U << 4);
    EXTI_RTSR &= ~(1U << B1_PIN);
    EXTI_FTSR |=  (1U << B1_PIN);
    EXTI_PR    =  (1U << B1_PIN);
    EXTI_IMR  |=  (1U << B1_PIN);

    /* TIM2: 16 MHz / 16000 = 1 kHz, 100 ticks = 100 ms */
    TIM2_PSC  = 16000U - 1U;
    TIM2_ARR  = 100U - 1U;
    TIM2_EGR  = (1U << 0);                   /* UG: load PSC now */
    TIM2_SR   = 0U;
    TIM2_DIER = (1U << 0);                   /* UIE */
}

static void interrupts_enable(void)
{
    /* Priority 6: less urgent than configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY (5),
       as every interrupt that calls a FromISR function must be */
    NVIC_IPR_BYTE(EXTI15_10_IRQn) = (uint8_t)(6U << 4);
    NVIC_IPR_BYTE(TIM2_IRQn)      = (uint8_t)(6U << 4);
    NVIC_ISER1 = (1U << (EXTI15_10_IRQn - 32U));
    NVIC_ISER0 = (1U << TIM2_IRQn);
    TIM2_CR1  |= (1U << 0);                  /* CEN */
}

int main(void)
{
    hardware_init();
    uart_puts("\r\nFreeRTOS semaphore example. Press B1.\r\n");

    button_semaphore = xSemaphoreCreateBinary();     /* starts "empty": the first take blocks */
    configASSERT(button_semaphore != NULL);

    xTaskCreate(button_task, "button", 256U, NULL, 2U, NULL);
    xTaskCreate(timer_task,  "timer",  128U, NULL, 1U, &timer_task_handle);

    interrupts_enable();                     /* only after the semaphore and the task exist */
    vTaskStartScheduler();

    for (;;)
    {
    }
}
