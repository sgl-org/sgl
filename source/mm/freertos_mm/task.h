#ifndef INC_TASK_H
#define INC_TASK_H

/* Minimal task.h compatibility header for the SGL freertos_mm backend.
 *
 * This header supplies the public allocator prototypes and no-op scheduler
 * hooks referenced by FreeRTOS heap_4.c.
 */

#include "FreeRTOS.h"

static inline void vTaskSuspendAll( void )
{
}

static inline BaseType_t xTaskResumeAll( void )
{
    return 0;
}

#define taskENTER_CRITICAL()    ( ( void ) 0 )
#define taskEXIT_CRITICAL()     ( ( void ) 0 )

void * pvPortMalloc( size_t xWantedSize );
void vPortFree( void * pv );
void * pvPortCalloc( size_t xNum,
                     size_t xSize );
size_t xPortGetFreeHeapSize( void );
size_t xPortGetMinimumEverFreeHeapSize( void );
void xPortResetHeapMinimumEverFreeHeapSize( void );
void vPortDefineHeapRegion( void * pvHeapStart,
                            size_t xHeapSize );
void vPortGetHeapStats( HeapStats_t * pxHeapStats );
void vPortHeapResetState( void );

#endif /* INC_TASK_H */
