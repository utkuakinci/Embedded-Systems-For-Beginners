/*
 * FreeRTOS configuration shared by the module 10 examples.
 *
 * Every setting is explained in the FreeRTOS documentation ("Customisation" /
 * FreeRTOSConfig.h). Values that come from the STM32F446 are marked with their source.
 */

#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/* ---- Scheduler ---- */
#define configUSE_PREEMPTION                    1           /* a higher-priority task that becomes ready runs at once */
#define configUSE_TIME_SLICING                  1           /* tasks of equal priority take turns every tick */
#define configCPU_CLOCK_HZ                      16000000UL  /* 16 MHz HSI, as in all examples */
#define configTICK_RATE_HZ                      1000U       /* 1 tick = 1 ms */
#define configMAX_PRIORITIES                    5           /* priorities 0 (idle) to 4 */
#define configMINIMAL_STACK_SIZE                128U        /* in words of 4 bytes: 512 bytes, used by the idle task */
#define configMAX_TASK_NAME_LEN                 16
#define configTICK_TYPE_WIDTH_IN_BITS           TICK_TYPE_WIDTH_32_BITS
#define configIDLE_SHOULD_YIELD                 1

/* ---- Memory: all objects come from one static array managed by heap_4.c ---- */
#define configSUPPORT_DYNAMIC_ALLOCATION        1
#define configSUPPORT_STATIC_ALLOCATION         0
#define configTOTAL_HEAP_SIZE                   ( 16U * 1024U )   /* 16 KB of the 128 KB RAM */

/* ---- Features ---- */
#define configUSE_MUTEXES                       1
#define configUSE_RECURSIVE_MUTEXES             0
#define configUSE_COUNTING_SEMAPHORES           1
#define configUSE_TASK_NOTIFICATIONS            1
#define configUSE_QUEUE_SETS                    0
#define configUSE_TIMERS                        0
#define configUSE_CO_ROUTINES                   0
#define configQUEUE_REGISTRY_SIZE               0

/* ---- Hooks: functions in freertos/hooks.c ---- */
#define configUSE_IDLE_HOOK                     0
#define configUSE_TICK_HOOK                     0
#define configUSE_MALLOC_FAILED_HOOK            1           /* vApplicationMallocFailedHook() */
#define configCHECK_FOR_STACK_OVERFLOW          2           /* vApplicationStackOverflowHook() */

/* ---- API functions to include ---- */
#define INCLUDE_vTaskDelay                      1
#define INCLUDE_xTaskDelayUntil                 1
#define INCLUDE_vTaskPrioritySet                1
#define INCLUDE_uxTaskPriorityGet               1
#define INCLUDE_uxTaskGetStackHighWaterMark     1
#define INCLUDE_xTaskGetSchedulerState          1
#define INCLUDE_vTaskSuspend                    1           /* also lets portMAX_DELAY mean "wait forever" */

/* ---- Interrupt priorities ----
 * The STM32F446 uses 4 priority bits: 16 levels, 0 = highest (RM0390, section 10.1.1).
 * Interrupts that call FreeRTOS "FromISR" functions must have a numerically equal or
 * higher (= less urgent) priority than configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY. */
#define configPRIO_BITS                                 4
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY         15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY    5
#define configKERNEL_INTERRUPT_PRIORITY      ( configLIBRARY_LOWEST_INTERRUPT_PRIORITY << ( 8 - configPRIO_BITS ) )
#define configMAX_SYSCALL_INTERRUPT_PRIORITY ( configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << ( 8 - configPRIO_BITS ) )

/* ---- Checks: stop in an endless loop with interrupts off, where the debugger shows the line ---- */
#define configASSERT( x )    if( ( x ) == 0 ) { taskDISABLE_INTERRUPTS(); for( ; ; ) { } }

/* ---- Connect the port's handlers to the names in examples/common/startup.c ---- */
#define vPortSVCHandler      SVC_Handler
#define xPortPendSVHandler   PendSV_Handler
#define xPortSysTickHandler  SysTick_Handler

#endif /* FREERTOS_CONFIG_H */
