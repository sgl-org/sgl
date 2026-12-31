/* source/mm/freertos_mm/sgl_mm.c
 *
 * MIT License
 *
 * Copyright(c) 2023-present All contributors of SGL
 * Document reference link: https://sgl-docs.readthedocs.io
 *
 * SGL memory interface adapter for FreeRTOS heap_4.
 * FreeRTOS-Kernel V11.3.3, portable/MemMang/heap_4.c (MIT), adapted to accept
 * the heap region at runtime through vPortDefineHeapRegion().
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <sgl_mm.h>
#include <sgl_log.h>
#include <sgl_cfgfix.h>
#include "task.h"

/* FreeRTOS heap_4 implements a first-fit allocator with coalescing of adjacent
 * free blocks over a single contiguous heap region.
 */
#define SGL_FREERTOS_PTR_SIZE       ((UINTPTR_MAX > 0xFFFFFFFFu) ? 8 : 4)
#define SGL_FREERTOS_ALIGN_SIZE     8
#define SGL_FREERTOS_BLOCK_LINK     (2 * SGL_FREERTOS_PTR_SIZE)
#define SGL_FREERTOS_BLOCK_HEADER   \
    (((SGL_FREERTOS_BLOCK_LINK) + (SGL_FREERTOS_ALIGN_SIZE - 1)) & ~7ULL)

/* Worst-case start alignment loss + one minimum aligned request + end marker.
 * The minimum aligned request is align_up(xHeapStructSize + 1, 8):
 * 16 bytes on 32-bit and 24 bytes on 64-bit.
 */
#define SGL_FREERTOS_MIN_REQUEST    \
    (((SGL_FREERTOS_BLOCK_HEADER) + 1 + (SGL_FREERTOS_ALIGN_SIZE - 1)) & ~7ULL)
#define SGL_FREERTOS_MIN_POOL_SIZE  \
    ((SGL_FREERTOS_ALIGN_SIZE - 1) + SGL_FREERTOS_MIN_REQUEST + SGL_FREERTOS_BLOCK_HEADER)

/* The MSB of xBlockSize is the allocated flag, so the largest free block must
 * stay below 2^(sizeof(size_t) * 8 - 1). */
#define SGL_FREERTOS_MAX_POOL_SIZE  (SIZE_MAX >> 1)

#if (CONFIG_SGL_HEAP_MEMORY_SIZE) < SGL_FREERTOS_MIN_POOL_SIZE
#error "freertos_mm: CONFIG_SGL_HEAP_MEMORY_SIZE is too small for heap_4 (need at least 31 bytes on 32-bit or 47 bytes on 64-bit)"
#endif

#if (CONFIG_SGL_HEAP_MEMORY_SIZE) > SGL_FREERTOS_MAX_POOL_SIZE
#error "freertos_mm: CONFIG_SGL_HEAP_MEMORY_SIZE is too large for heap_4 (block size must be smaller than 2^(sizeof(size_t) * 8 - 1))"
#endif

static size_t g_total_pool_size = 0;

static size_t freertos_mm_usable_size(const void *p)
{
    /* heap_4.c places BlockLink_t immediately before the returned payload.
     * xBlockSize is the last size_t of that header and its MSB is set while
     * the block is allocated. */
    size_t block_size = *((const size_t *)p - 1);
    block_size &= SIZE_MAX >> 1;
    return block_size - SGL_FREERTOS_BLOCK_HEADER;
}

/**
 * @brief  initialize memory pool
 */
void sgl_mm_init(void *mem_start, size_t len)
{
    vPortDefineHeapRegion(mem_start, len);
    g_total_pool_size = len;
}

/**
 * @brief  add memory pool
 * @note   heap_4 manages a single contiguous pool, extra pools are not supported
 */
void sgl_mm_add_pool(void *mem_start, size_t len)
{
    SGL_UNUSED(mem_start);
    SGL_UNUSED(len);
    SGL_LOG_ERROR("sgl_mm_add_pool is not supported");
    SGL_ASSERT(0);
}

void* sgl_malloc(size_t size)
{
    void *ret = pvPortMalloc(size);
    if (ret == NULL) {
        SGL_LOG_ERROR("out of memory");
    }
    return ret;
}

void* sgl_realloc(void *p, size_t size)
{
    if (p == NULL) {
        return sgl_malloc(size);
    }
    if (size == 0) {
        sgl_free(p);
        return NULL;
    }

    size_t old_size = freertos_mm_usable_size(p);
    void *ret = pvPortMalloc(size);
    if (ret == NULL) {
        SGL_LOG_ERROR("out of memory");
        return NULL;
    }

    memcpy(ret, p, old_size < size ? old_size : size);
    vPortFree(p);
    return ret;
}

void sgl_free(void *p)
{
    if (p) {
        vPortFree(p);
    }
}

sgl_mm_monitor_t sgl_mm_get_monitor(void)
{
    sgl_mm_monitor_t mon = {0};

    if (g_total_pool_size == 0) {
        return mon;
    }

    size_t free_bytes = xPortGetFreeHeapSize();
    mon.total_size = g_total_pool_size;
    mon.free_size = free_bytes;
    mon.used_size = g_total_pool_size - free_bytes;
    
    uint32_t total_rate = (uint64_t)mon.used_size * 10000U / (uint32_t)g_total_pool_size;
    int int_part = (int)(total_rate / 100);
    int dec_part = (int)(total_rate % 100);
    mon.used_rate = (size_t)((int_part << 8) | (dec_part & 0xFF));

    return mon;
}
