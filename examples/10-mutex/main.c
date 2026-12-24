/*
 * FreeRTOS mutex: two tasks share one UART.
 *
 * Two tasks with the same priority print a whole line every 20 ms. A line takes
 * about 4 ms to send at 115200 baud, and FreeRTOS switches between tasks of the
 * same priority every 1 ms tick (time slicing). So without protection, one task
 * is interrupted in the middle of its line, and the other one's letters end up in it.
 *
 *   normally      each task takes the mutex before its line and gives it back after
 *   B1 held       the tasks skip the mutex: the lines get mixed up
 *
 * Output on USART2 (ST-LINK virtual COM port), 115200 baud.
 *
 * Clocks: 16 MHz HSI. FreeRTOS tick: 1 ms.
 */

#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)
#define GPIOC_IDR       (*(volatile uint32_t *)0x40020810U)

#define USART2_SR       (*(volatile uint32_t *)0x40004400U)
#define USART2_DR       (*(volatile uint32_t *)0x40004404U)
#define USART2_BRR      (*(volatile uint32_t *)0x40004408U)
#define USART2_CR1      (*(volatile uint32_t *)0x4000440CU)

#define B1_PIN          13U

static SemaphoreHandle_t uart_mutex;

/* Watch these in the debugger */
volatile uint32_t lines_protected;
volatile uint32_t lines_unprotected;
volatile uint32_t waited_for_mutex;          /* the mutex was taken by the other task */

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

static int b1_held(void)
{
    return (GPIOC_IDR & (1U << B1_PIN)) == 0U;   /* B1 pulls PC13 low */
}

/* Both tasks run this code. The parameter is the line to print. */
static void printer_task(void *parameter)
{
    const char *line = (const char *)parameter;

    for (;;)
    {
        if (!b1_held())
        {
            /* Try without waiting first, only to count how often the other task has it */
            if (xSemaphoreTake(uart_mutex, 0) != pdTRUE)
            {
                waited_for_mutex++;
                xSemaphoreTake(uart_mutex, portMAX_DELAY);  /* blocked until the other task gives it back */
            }

            uart_puts(line);                 /* nobody else prints in between */
            lines_protected++;

            xSemaphoreGive(uart_mutex);      /* the same task that took it gives it back */
        }
        else
        {
            uart_puts(line);                 /* unprotected: the other task can cut in */
            lines_unprotected++;
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

static void hardware_init(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 2);    /* GPIOAEN, GPIOCEN */
    RCC_APB1ENR |= (1U << 17);               /* USART2EN */

    GPIOA_MODER &= ~((3U << (2U * 2U)) | (3U << (3U * 2U)));
    GPIOA_MODER |=  (2U << (2U * 2U)) | (2U << (3U * 2U));
    GPIOA_AFRL  &= ~((0xFU << (2U * 4U)) | (0xFU << (3U * 4U)));
    GPIOA_AFRL  |=  (7U << (2U * 4U)) | (7U << (3U * 4U));
    USART2_BRR = (8U << 4) | 11U;                                     /* 115200 baud */
    USART2_CR1 = (1U << 13) | (1U << 3) | (1U << 2);                  /* UE, TE, RE */
}

int main(void)
{
    hardware_init();
    uart_puts("\r\nFreeRTOS mutex example. Hold B1 to print without the mutex.\r\n");

    uart_mutex = xSemaphoreCreateMutex();    /* starts "available" */
    configASSERT(uart_mutex != NULL);

    /* Same code, same priority, different lines (about 45 characters each) */
    xTaskCreate(printer_task, "upper", 128U, (void *)"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\r\n", 1U, NULL);
    xTaskCreate(printer_task, "lower", 128U, (void *)"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\r\n", 1U, NULL);

    vTaskStartScheduler();

    for (;;)
    {
    }
}
