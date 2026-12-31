#ifndef INC_FREERTOS_H
#define INC_FREERTOS_H

/* Minimal FreeRTOS compatibility header for the SGL freertos_mm backend.
 *
 * The vendored FreeRTOS-Kernel V11.3.3 heap_4.c only needs a small subset of
 * FreeRTOS.h / portable.h.  Providing these definitions locally keeps the
 * allocator independent of any RTOS kernel and avoids exposing stub headers
 * on the global include path of a real FreeRTOS application.
 */

#include <stddef.h>
#include <stdint.h>

/* Heap configuration */
#define configSUPPORT_DYNAMIC_ALLOCATION    1
#define configUSE_MALLOC_FAILED_HOOK        0

#ifndef configHEAP_CLEAR_MEMORY_ON_FREE
#define configHEAP_CLEAR_MEMORY_ON_FREE     0
#endif

#ifndef configENABLE_HEAP_PROTECTOR
#define configENABLE_HEAP_PROTECTOR         0
#endif

/* 8-byte alignment matches natural alignment of both 32-bit and 64-bit
 * targets and keeps xHeapStructSize equal to sizeof(BlockLink_t). */
#define portBYTE_ALIGNMENT                  8
#define portBYTE_ALIGNMENT_MASK             ( portBYTE_ALIGNMENT - 1 )
#define portPOINTER_SIZE_TYPE               uintptr_t

typedef int32_t  BaseType_t;
typedef uint32_t TickType_t;
#define portMAX_DELAY                       ( ( TickType_t ) 0xffffffffUL )

/* Kernel glue: SGL uses the allocator from a single context, so the
 * scheduler hooks used by heap_4.c compile to no-ops. */
#ifndef PRIVILEGED_FUNCTION
#define PRIVILEGED_FUNCTION
#endif

#ifndef PRIVILEGED_DATA
#define PRIVILEGED_DATA
#endif

#ifndef configASSERT
#define configASSERT( x )                   ( ( void ) ( x ) )
#endif

#ifndef mtCOVERAGE_TEST_MARKER
#define mtCOVERAGE_TEST_MARKER()
#endif

#ifndef traceMALLOC
#define traceMALLOC( pvAddress, uiSize )    ( ( void ) 0 )
#endif

#ifndef traceFREE
#define traceFREE( pvAddress, uiSize )      ( ( void ) 0 )
#endif

/* portable.h subset */
typedef struct xHeapStats
{
    size_t xAvailableHeapSpaceInBytes;
    size_t xSizeOfLargestFreeBlockInBytes;
    size_t xSizeOfSmallestFreeBlockInBytes;
    size_t xNumberOfFreeBlocks;
    size_t xMinimumEverFreeBytesRemaining;
    size_t xNumberOfSuccessfulAllocations;
    size_t xNumberOfSuccessfulFrees;
} HeapStats_t;

#endif /* INC_FREERTOS_H */
