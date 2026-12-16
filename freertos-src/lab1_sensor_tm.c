/* Lab 1: Two tasks, one queue - the basic pattern of all on-board software.
 * Replaces the contents of main_blinky.c in the demo CORTEX_MPS2_QEMU_IAR_GCC.
 * The function name main_blinky() stays, because main.c calls it. */
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

typedef struct {
    uint32_t   seq;        /* sequence number: gaps = lost measurements */
    TickType_t stamp;      /* timestamp in ticks (1 tick = 1 ms in this demo) */
    int16_t    temp_c10;   /* temperature in 1/10 degree: fixed point instead of float */
} SensorMsg;

static QueueHandle_t xSensorQueue;

/* High priority: reads the "sensor" exactly every 100 ms (10 Hz). */
static void prvSensorTask( void * pvParameters )
{
    ( void ) pvParameters;
    TickType_t xLastWake = xTaskGetTickCount();
    uint32_t seq = 0;

    for( ;; )
    {
        /* xTaskDelayUntil instead of vTaskDelay: fixed rate WITHOUT drift */
        xTaskDelayUntil( &xLastWake, pdMS_TO_TICKS( 100 ) );

        SensorMsg m;
        m.seq = seq++;
        m.stamp = xTaskGetTickCount();
        m.temp_c10 = ( int16_t ) ( 215 + ( int16_t ) ( m.seq % 7U ) );

        /* Timeout 0: a sensor task must NEVER block. Better to drop the value and report it. */
        if( xQueueSend( xSensorQueue, &m, 0 ) != pdPASS )
        {
            printf( "WARN: queue full, measurement %u dropped\r\n", ( unsigned ) m.seq );
        }
    }
}

/* Lower priority: builds "telemetry" from the measurements. */
static void prvTelemetryTask( void * pvParameters )
{
    ( void ) pvParameters;
    SensorMsg m;

    for( ;; )
    {
        /* Waits at most 500 ms. If nothing arrives, the sensor path is dead -> FDIR. */
        if( xQueueReceive( xSensorQueue, &m, pdMS_TO_TICKS( 500 ) ) == pdPASS )
        {
            if( ( m.seq % 10U ) == 0U )   /* print only once per second */
            {
                printf( "[%6u ms] TM seq=%u temp=%d.%d C\r\n",
                        ( unsigned ) m.stamp, ( unsigned ) m.seq,
                        m.temp_c10 / 10, m.temp_c10 % 10 );
            }
        }
        else
        {
            printf( "FDIR: sensor timeout!\r\n" );
        }
    }
}

void main_blinky( void )
{
    xSensorQueue = xQueueCreate( 8, sizeof( SensorMsg ) );
    configASSERT( xSensorQueue != NULL );

    xTaskCreate( prvSensorTask,    "SENS", configMINIMAL_STACK_SIZE * 2, NULL, tskIDLE_PRIORITY + 3, NULL );
    xTaskCreate( prvTelemetryTask, "TM",   configMINIMAL_STACK_SIZE * 2, NULL, tskIDLE_PRIORITY + 2, NULL );

    vTaskStartScheduler();   /* only returns if there was not enough heap */
    for( ;; ) { }
}
