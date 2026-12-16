/*
* This is a blinky demo application that simulate the Mars-Pathfinder-Bug from 1997.
* Just replace main_blinky.c. Build once with USE_MUTEX 0, and once with USE_MUTEX 1 
*/

#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#define USE_MUTEX 1 /* This is a binary semaphore. 0 means no inter-task protection, 1 MUTEX is priority inheritance */

static SemaphoreHandle_t xBusLock; 

/* Calculates and don't block - simulates real work. */
static void prvBusyWork( uint32_t ms )
{
    TickType_t start= xTaskGetTickCount();
    while( ( xTaskGetTickCount() - start ) < pdMS_TO_TICKS( ms ) ) { }
}

/* LOW: get the bus and needs 50ms. Starts at t=0 every second*/
static void prvLowTask( void * pv )
{
    ( void ) pv;
    TickType_t xLast= xTaskGetTickCount();
    for( ;; )
    {
        xSemaphoreTake( xBusLock, portMAX_DELAY );
        prvBusyWork( 50 );
        xSemaphoreGive( xBusLock );
        printf( "LOW finished work\r\n" );
        xTaskDelayUntil( &xLast, pdMS_TO_TICKS( 1000 ) );
    }
}

/* HIGH: will make use of the bus at t=10ms. Must wait for the workload of LOW (~40ms) */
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
        
        /* sometimes Books tell unsigned long - but this is wrong in this case */

        printf( "HIGH waited %u ms for bus %s\r\n", (unsigned) waited , waited > 100 ? "<-- PRIORITY INVERSION!" : "OK" );
        xTaskDelayUntil( &xLast, pdMS_TO_TICKS( 1000 ) );
    }
}


/* MID: don't need the bus, but works on t = 15 ms for 300 ms. */
static void prvMediumTask( void * pv )
{
    ( void ) pv;
    vTaskDelay( pdMS_TO_TICKS( 15 ) );
    TickType_t xLast= xTaskGetTickCount();
    for( ;; )
    {
        prvBusyWork( 300 );
        printf( "MEDIUM finished work\r\n" );
        xTaskDelayUntil( &xLast, pdMS_TO_TICKS( 1000 ) );
    }
}

void main_blinky( void )
{
#if USE_MUTEX
    xBusLock = xSemaphoreCreateMutex();
#else
    xBusLock = xSemaphoreCreateBinary();
    xSemaphoreGive( xBusLock );
#endif
    configASSERT( xBusLock != NULL );

    xTaskCreate( prvLowTask, "LOW", configMINIMAL_STACK_SIZE * 2, NULL, tskIDLE_PRIORITY + 1, NULL );
    xTaskCreate( prvMediumTask, "MED", configMINIMAL_STACK_SIZE * 2, NULL, tskIDLE_PRIORITY + 2, NULL );
    xTaskCreate( prvHighTask, "HIGH", configMINIMAL_STACK_SIZE * 2, NULL, tskIDLE_PRIORITY + 3, NULL );

    printf( "Starting scheduler\r\n" );
    vTaskStartScheduler();
    for( ;; )
    {
        /* Should never get here! */
    }
}
/*
Without the mutex, the HIGH task will wait for more than 100ms for the bus, which is a priority inversion problem. With the mutex, the HIGH task will wait less than 100ms, which is the expected behavior.
see: 
Starting scheduler
MEDIUM finished work
HIGH waited 305 ms for bus <-- PRIORITY INVERSION!
LOW finished work
MEDIUM finished work
HIGH waited 305 ms for bus <-- PRIORITY INVERSION!
LOW finished work
MEDIUM finished work
HIGH waited 305 ms for bus <-- PRIORITY INVERSION!
LOW finished work
MEDIUM finished work
HIGH waited 305 ms for bus <-- PRIORITY INVERSION!
LOW finished work
MEDIUM finished work
HIGH waited 305 ms for bus <-- PRIORITY INVERSION!
LOW finished work

With the mutex, the output will be:
Starting scheduler
HIGH waited 40 ms for bus OK
MEDIUM finished work
LOW finished work
HIGH waited 40 ms for bus OK
MEDIUM finished work
LOW finished work
HIGH waited 40 ms for bus OK
MEDIUM finished work
LOW finished work
HIGH waited 40 ms for bus OK
MEDIUM finished work
LOW finished work
HIGH waited 40 ms for bus OK
MEDIUM finished work
LOW finished work
HIGH waited 40 ms for bus OK
MEDIUM finished work
LOW finished work
HIGH waited 40 ms for bus OK
MEDIUM finished work
LOW finished work

With USE_MUTEX 0 HIGH waits every second approx. 340–350 ms
With USE_MUTEX 1 only about 40 ms and sends („ok”).
*/