/*
 * FreeRTOS queues: two producers, one consumer, one queue.
 *
 *   sensor task        reads the potentiometer on A0 every 50 ms and sends a message
 *                      when the value has changed by more than 40 counts
 *   USART2 interrupt   sends a message for every received character (xQueueSendFromISR)
 *   printer task       waits for messages and prints them. If nothing arrives for
 *                      3 seconds, xQueueReceive() times out and it says so.
 *
 * Only the printer task uses the UART for output, so no two tasks ever print at once.
 * Output on USART2 (ST-LINK virtual COM port), 115200 baud.
 *
 * Clocks: 16 MHz HSI. FreeRTOS tick: 1 ms.
 */

#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB1ENR     (*(volatile uint32_t *)0x40023840U)
#define RCC_APB2ENR     (*(volatile uint32_t *)0x40023844U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_AFRL      (*(volatile uint32_t *)0x40020020U)

#define USART2_SR       (*(volatile uint32_t *)0x40004400U)
#define USART2_DR       (*(volatile uint32_t *)0x40004404U)
#define USART2_BRR      (*(volatile uint32_t *)0x40004408U)
#define USART2_CR1      (*(volatile uint32_t *)0x4000440CU)

#define ADC1_SR         (*(volatile uint32_t *)0x40012000U)
#define ADC1_CR2        (*(volatile uint32_t *)0x40012008U)
#define ADC1_SMPR2      (*(volatile uint32_t *)0x40012010U)
#define ADC1_SQR3       (*(volatile uint32_t *)0x40012034U)
#define ADC1_DR         (*(volatile uint32_t *)0x4001204CU)

#define NVIC_ISER1      (*(volatile uint32_t *)0xE000E104U)
#define NVIC_IPR_BYTE(n) (*(volatile uint8_t *)(0xE000E400U + (n)))

#define USART2_IRQn     38U
#define QUEUE_LENGTH    10U
#define CHANGE_LIMIT    40                   /* ADC counts: smaller changes are noise */

/* One queue item. The queue stores a copy of it, not a pointer. */
typedef enum
{
    SOURCE_SENSOR,
    SOURCE_KEY
} source_t;

typedef struct
{
    source_t source;
    uint16_t value;                          /* ADC reading, or the character */
} message_t;

static QueueHandle_t messages;

/* Watch these in the debugger */
volatile uint32_t sent_by_sensor;
volatile uint32_t sent_by_interrupt;
volatile uint32_t queue_full;
volatile uint32_t timeouts;

/* ---- UART ---- */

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

void USART2_IRQHandler(void)
{
    uint32_t status = USART2_SR;

    if ((status & ((1U << 5) | (1U << 3))) != 0U)          /* RXNE or ORE */
    {
        message_t message = { SOURCE_KEY, (uint16_t)(USART2_DR & 0xFFU) };
        BaseType_t higher_priority_task_woken = pdFALSE;

        /* Never block in an interrupt: the FromISR version returns at once */
        if (xQueueSendFromISR(messages, &message, &higher_priority_task_woken) == pdPASS)
        {
            sent_by_interrupt++;
        }
        else
        {
            queue_full++;
        }

        /* If the message woke a task with a higher priority than the one that was
           interrupted, switch to it as soon as this handler returns. */
        portYIELD_FROM_ISR(higher_priority_task_woken);
    }
}

/* ---- ADC ---- */

static uint16_t adc_read(void)
{
    ADC1_CR2 |= (1U << 30);                  /* SWSTART */
    while ((ADC1_SR & (1U << 1)) == 0U)      /* EOC */
    {
    }
    return (uint16_t)ADC1_DR;
}

/* ---- Tasks ---- */

static void sensor_task(void *parameter)
{
    (void)parameter;
    int32_t last_sent = -1000;

    for (;;)
    {
        uint16_t raw = adc_read();
        int32_t change = (int32_t)raw - last_sent;

        if ((change > CHANGE_LIMIT) || (change < -CHANGE_LIMIT))
        {
            message_t message = { SOURCE_SENSOR, raw };

            /* Wait up to 10 ms for room in the queue, then give up */
            if (xQueueSend(messages, &message, pdMS_TO_TICKS(10)) == pdPASS)
            {
                sent_by_sensor++;
                last_sent = raw;
            }
            else
            {
                queue_full++;
            }
        }

        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

static void printer_task(void *parameter)
{
    (void)parameter;
    message_t message;

    for (;;)
    {
        /* Blocked until a message arrives, or for at most 3 seconds */
        if (xQueueReceive(messages, &message, pdMS_TO_TICKS(3000)) == pdPASS)
        {
            if (message.source == SOURCE_SENSOR)
            {
                uart_puts("A0 = ");
                uart_putdec(message.value);
            }
            else
            {
                uart_puts("key '");
                uart_putc((char)message.value);
                uart_puts("'");
            }
            uart_puts("   (");
            uart_putdec((uint32_t)uxQueueMessagesWaiting(messages));
            uart_puts(" more waiting)\r\n");
        }
        else
        {
            timeouts++;
            uart_puts("nothing new for 3 s\r\n");
        }
    }
}

static void hardware_init(void)
{
    RCC_AHB1ENR |= (1U << 0);                /* GPIOAEN */
    RCC_APB1ENR |= (1U << 17);               /* USART2EN */
    RCC_APB2ENR |= (1U << 8);                /* ADC1EN */

    /* PA2, PA3: USART2. PA0: analog. */
    GPIOA_MODER &= ~((3U << (2U * 2U)) | (3U << (3U * 2U)));
    GPIOA_MODER |=  (2U << (2U * 2U)) | (2U << (3U * 2U)) | (3U << 0);
    GPIOA_AFRL  &= ~((0xFU << (2U * 4U)) | (0xFU << (3U * 4U)));
    GPIOA_AFRL  |=  (7U << (2U * 4U)) | (7U << (3U * 4U));
    USART2_BRR = (8U << 4) | 11U;                                     /* 115200 baud */
    USART2_CR1 = (1U << 13) | (1U << 5) | (1U << 3) | (1U << 2);      /* UE, RXNEIE, TE, RE */

    ADC1_SMPR2 |= (7U << 0);                 /* channel 0: 480 cycles */
    ADC1_SQR3   = 0U;
    ADC1_CR2   |= (1U << 0);                 /* ADON */
}

int main(void)
{
    hardware_init();
    uart_puts("\r\nFreeRTOS queue example. Turn the potentiometer or type something.\r\n");

    /* Room for 10 messages, each sizeof(message_t) bytes, copied in and out */
    messages = xQueueCreate(QUEUE_LENGTH, sizeof(message_t));
    configASSERT(messages != NULL);

    xTaskCreate(sensor_task,  "sensor",  128U, NULL, 2U, NULL);
    xTaskCreate(printer_task, "printer", 256U, NULL, 1U, NULL);

    /* The interrupt uses the queue, so enable it only after the queue exists.
       Its priority (6) must not be more urgent than configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY (5). */
    NVIC_IPR_BYTE(USART2_IRQn) = (uint8_t)(6U << 4);
    NVIC_ISER1 = (1U << (USART2_IRQn - 32U));

    vTaskStartScheduler();

    for (;;)
    {
    }
}
