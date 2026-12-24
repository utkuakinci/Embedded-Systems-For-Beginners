/*
 * Functions that FreeRTOS calls when something has gone wrong.
 * Shared by the module 10 examples. Set a breakpoint here while testing.
 */

#include "FreeRTOS.h"
#include "task.h"

/* Watch these in the debugger after the program has stopped */
volatile const char *overflowed_task;        /* name of the task whose stack overflowed */
volatile uint32_t    malloc_failed;

/* configCHECK_FOR_STACK_OVERFLOW: a task used more stack than it was given */
void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    overflowed_task = name;
    taskDISABLE_INTERRUPTS();
    for (;;)
    {
    }
}

/* configUSE_MALLOC_FAILED_HOOK: the FreeRTOS heap (configTOTAL_HEAP_SIZE) is full */
void vApplicationMallocFailedHook(void)
{
    malloc_failed = 1U;
    taskDISABLE_INTERRUPTS();
    for (;;)
    {
    }
}
