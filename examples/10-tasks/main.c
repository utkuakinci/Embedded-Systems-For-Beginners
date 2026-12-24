/*
 * FreeRTOS tasks: four independent jobs, each written as its own endless loop.
 *
 *   blink       priority 1  LD2 (PA5): toggles every 500 ms with vTaskDelay()
 *   pulse       priority 1  external LED (PA6, D12): exactly every 100 ms with xTaskDelayUntil()
 *   monitor     priority 2  prints uptime, free heap, and each task's unused stack every 2 s
 *   hog         priority 3  does nothing, until B1 is held: then it never blocks,
 *                           and the lower-priority tasks get no CPU time at all
 *
 * Output on USART2 (ST-LINK virtual COM port), 115200 baud.
 *
 * Clocks: 16 MHz HSI. FreeRTOS tick: 1 ms.
 */

#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)
#define GPIOA_ODR       (*(volatile uint32_t *)0x40020014U)
#define GPIOA_BSRR      (*(volatile uint32_t *)0x40020018U)
#define GPIOC_IDR       (*(volatile uint32_t *)0x40020810U)

#define USART2_SR       (*(volatile uint32_t *)0x40004400U)
#define USART2_DR       (*(volatile uint32_t *)0x40004404U)
#define USART2_BRR      (*(volatile uint32_t *)0x40004408U)
#define USART2_CR1      (*(volatile uint32_t *)0x4000440CU)

#define LD2_PIN         5U
#define EXT_LED_PIN     6U
#define B1_PIN          13U

static TaskHandle_t blink_handle;
static TaskHandle_t pulse_handle;
static TaskHandle_t monitor_handle;
static TaskHandle_t hog_handle;

/* Watch these in the debugger */
volatile uint32_t blink_count;
volatile uint32_t pulse_count;
volatile uint32_t hogging;

/* ---- Hardware helpers ---- */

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

static void hardware_init(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 2);    /* GPIOAEN, GPIOCEN */
    RCC_APB1ENR |= (1U << 17);               /* USART2EN */

    GPIOA_MODER &= ~((3U << (LD2_PIN * 2U)) | (3U << (EXT_LED_PIN * 2U)));
    GPIOA_MODER |=  (1U << (LD2_PIN * 2U)) | (1U << (EXT_LED_PIN * 2U));     /* outputs */

    GPIOA_MODER &= ~((3U << (2U * 2U)) | (3U << (3U * 2U)));
    GPIOA_MODER |=  (2U << (2U * 2U)) | (2U << (3U * 2U));
    GPIOA_AFRL  &= ~((0xFU << (2U * 4U)) | (0xFU << (3U * 4U)));
    GPIOA_AFRL  |=  (7U << (2U * 4U)) | (7U << (3U * 4U));                   /* PA2, PA3: USART2 */
    USART2_BRR = (8U << 4) | 11U;                                             /* 115200 baud */
    USART2_CR1 = (1U << 13) | (1U << 3) | (1U << 2);                          /* UE, TE, RE */
}

/* ---- Tasks ---- */

static void blink_task(void *parameter)
{
    (void)parameter;

    for (;;)
    {
        toggle(LD2_PIN);
        blink_count++;
        vTaskDelay(pdMS_TO_TICKS(500));      /* blocked for 500 ms: other tasks run meanwhile */
    }
}

static void pulse_task(void *parameter)
{
    (void)parameter;
    TickType_t last_wake = xTaskGetTickCount();

    for (;;)
    {
        toggle(EXT_LED_PIN);
        pulse_count++;
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(100));   /* exactly 100 ms after the last wake-up */
    }
}

static void print_stack(const char *name, TaskHandle_t task)
{
    uart_puts("  ");
    uart_puts(name);
    uart_puts(": ");
    uart_putdec((uint32_t)uxTaskGetStackHighWaterMark(task) * 4U);   /* the function counts words */
    uart_puts(" bytes of stack never used\r\n");
}

static void monitor_task(void *parameter)
{
    (void)parameter;

    for (;;)
    {
        uart_puts("\r\nuptime ");
        uart_putdec((uint32_t)(xTaskGetTickCount() / configTICK_RATE_HZ));
        uart_puts(" s, free heap ");
        uart_putdec((uint32_t)xPortGetFreeHeapSize());
        uart_puts(" bytes\r\n");

        print_stack("blink  ", blink_handle);
        print_stack("pulse  ", pulse_handle);
        print_stack("monitor", monitor_handle);
        print_stack("hog    ", hog_handle);

        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

static void hog_task(void *parameter)
{
    (void)parameter;

    for (;;)
    {
        hogging = ((GPIOC_IDR & (1U << B1_PIN)) == 0U) ? 1U : 0U;   /* B1 pulls PC13 low */

        if (hogging == 0U)
        {
            vTaskDelay(pdMS_TO_TICKS(10));   /* normally: check the button 100 times per second */
        }
        /* While B1 is held, the loop never blocks. As the highest-priority ready task,
           it keeps the CPU, and every task with a lower priority stops. */
    }
}

int main(void)
{
    hardware_init();
    uart_puts("\r\nFreeRTOS tasks example. Hold B1 to let the hog task take the CPU.\r\n");

    /* name, stack size in words, parameter, priority, handle */
    xTaskCreate(blink_task,   "blink",   128U, NULL, 1U, &blink_handle);
    xTaskCreate(pulse_task,   "pulse",   128U, NULL, 1U, &pulse_handle);
    xTaskCreate(monitor_task, "monitor", 256U, NULL, 2U, &monitor_handle);
    xTaskCreate(hog_task,     "hog",     128U, NULL, 3U, &hog_handle);

    vTaskStartScheduler();                   /* starts the first task, never returns */

    for (;;)
    {
        /* only reached if there wasn't enough heap for the idle task */
    }
}
