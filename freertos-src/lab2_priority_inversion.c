/* Lab 2: Experience priority inversion live (the Mars Pathfinder bug of 1997).
 * Replaces the contents of main_blinky.c. Build once with USE_MUTEX 0 and once with 1. */
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#define USE_MUTEX    0   /* 0 = binary semaphore (no inheritance), 1 = mutex with priority inheritance */

static SemaphoreHandle_t xBusLock;   /* protects e.g. a shared I2C bus */

/* Computes actively (does NOT block), like real work. */
static void prvBusyWork( uint32_t ms )
{
    TickType_t start = xTaskGetTickCount();
    while( ( xTaskGetTickCount() - start ) < pdMS_TO_TICKS( ms ) ) { }
}

/* LOW: takes the bus and needs it for 50 ms. Starts at t = 0 of every second. */
static void prvLowTask( void * pv )
{
    ( void ) pv;
    TickType_t xLast = xTaskGetTickCount();
    for( ;; )
    {
        xSemaphoreTake( xBusLock, portMAX_DELAY );
        prvBusyWork( 50 );
        xSemaphoreGive( xBusLock );
        xTaskDelayUntil( &xLast, pdMS_TO_TICKS( 1000 ) );
    }
}

/* HIGH: wants the bus at t = 10 ms. Should only have to wait for the rest of LOW (~40 ms). */
static void prvHighTask( void * pv )
{
    ( void ) pv;
    vTaskDelay( pdMS_TO_TICKS( 10 ) );
    TickType_t xLast = xTaskGetTickCount();
    for( ;; )
    {
        TickType_t t0 = xTaskGetTickCount();
        xSemaphoreTake( xBusLock, portMAX_DELAY );
        TickType_t waited = xTaskGetTickCount() - t0;
        xSemaphoreGive( xBusLock );
        printf( "HIGH waited %3u ms for the bus %s\r\n", ( unsigned ) waited,
                waited > 100 ? "<-- PRIORITY INVERSION!" : "(ok)" );
        xTaskDelayUntil( &xLast, pdMS_TO_TICKS( 1000 ) );
    }
}

/* MEDIUM: does not need the bus at all, but computes from t = 15 ms for 300 ms. */
static void prvMediumTask( void * pv )
{
    ( void ) pv;
    vTaskDelay( pdMS_TO_TICKS( 15 ) );
    TickType_t xLast = xTaskGetTickCount();
    for( ;; )
    {
        prvBusyWork( 300 );
        xTaskDelayUntil( &xLast, pdMS_TO_TICKS( 1000 ) );
    }
}

void main_blinky( void )
{
#if USE_MUTEX
    xBusLock = xSemaphoreCreateMutex();
#else
    xBusLock = xSemaphoreCreateBinary();
    xSemaphoreGive( xBusLock );         /* a binary semaphore starts "empty" */
#endif
    configASSERT( xBusLock != NULL );

    xTaskCreate( prvLowTask,    "LOW",  configMINIMAL_STACK_SIZE * 2, NULL, tskIDLE_PRIORITY + 1, NULL );
    xTaskCreate( prvMediumTask, "MED",  configMINIMAL_STACK_SIZE * 2, NULL, tskIDLE_PRIORITY + 2, NULL );
    xTaskCreate( prvHighTask,   "HIGH", configMINIMAL_STACK_SIZE * 2, NULL, tskIDLE_PRIORITY + 3, NULL );

    printf( "Lab 2: %s\r\n", USE_MUTEX ? "MUTEX (with priority inheritance)" : "BINARY SEMAPHORE (no inheritance)" );
    vTaskStartScheduler();
    for( ;; ) { }
}
