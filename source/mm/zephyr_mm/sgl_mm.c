/* source/mm/zephyr_mm/sgl_mm.c
 *
 * MIT License
 *
 * Copyright(c) 2023-present All contributors of SGL
 * Document reference link: https://sgl-docs.readthedocs.io
 *
 * SGL memory interface adapter for Zephyr's sys_heap.
 * Zephyr sys_heap source: Zephyr v3.7.0, lib/heap/heap.c, lib/heap/heap.h,
 * include/zephyr/sys/sys_heap.h (Apache-2.0).
 */

#include <stdint.h>
#include <stddef.h>
#include <sgl_mm.h>
#include <sgl_log.h>
#include <sgl_cfgfix.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/sys_heap.h>
#include "heap.h"

/* Compile-time check of memory pool size range (sys_heap chunk header/index limits) */
#if defined(CONFIG_SYS_HEAP_SMALL_ONLY)
/* Explicitly forced small heap: 16-bit chunk fields, 15-bit chunk count, max 0x7fff 8-byte units */
#define SGL_ZEPHYR_MIN_POOL_SIZE 58
#define SGL_ZEPHYR_MAX_POOL_SIZE 262143ULL
#elif UINTPTR_MAX > 0xFFFFFFFFu
/* 64-bit platforms always use the big heap path (8-byte chunk header, 32-bit chunk fields) */
#define SGL_ZEPHYR_MIN_POOL_SIZE 70
#define SGL_ZEPHYR_MAX_POOL_SIZE 17179869183ULL /* (0x7fffffff * 8) + 7 */
#else
/* 32-bit platforms use the small heap for small pools and the big heap for large pools automatically */
#define SGL_ZEPHYR_MIN_POOL_SIZE 58
#define SGL_ZEPHYR_MAX_POOL_SIZE 17179869183ULL
#endif

#if (CONFIG_SGL_HEAP_MEMORY_SIZE) < SGL_ZEPHYR_MIN_POOL_SIZE
#error "zephyr_mm: CONFIG_SGL_HEAP_MEMORY_SIZE is too small for sys_heap (need at least 70 bytes for big heap or 58 bytes for small heap, including heap metadata and worst-case alignment)"
#endif

#if (CONFIG_SGL_HEAP_MEMORY_SIZE) > SGL_ZEPHYR_MAX_POOL_SIZE
#error "zephyr_mm: CONFIG_SGL_HEAP_MEMORY_SIZE is too large for sys_heap (max 17179869183 bytes with 32-bit chunk fields, 262143 bytes when CONFIG_SYS_HEAP_SMALL_ONLY is set)"
#endif

static struct sys_heap g_zephyr_heap;
static size_t g_total_pool_size = 0;

/**
 * @brief  initialize memory pool
 */
void sgl_mm_init(void *mem_start, size_t len)
{
    sys_heap_init(&g_zephyr_heap, mem_start, len);
    g_total_pool_size = len;
}

/**
 * @brief  add memory pool
 * @note   sys_heap manages a single contiguous pool, extra pools are not supported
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
    void *ret = sys_heap_alloc(&g_zephyr_heap, size);
    if (!ret) {
        SGL_LOG_ERROR("out of memory");
    }
    return ret;
}

void* sgl_realloc(void *p, size_t size)
{
    void *ret = sys_heap_realloc(&g_zephyr_heap, p, size);
    if (!ret && size != 0) {
        SGL_LOG_ERROR("out of memory");
    }
    return ret;
}

void sgl_free(void *p)
{
    if (p) {
        sys_heap_free(&g_zephyr_heap, p);
    }
}

sgl_mm_monitor_t sgl_mm_get_monitor(void)
{
    sgl_mm_monitor_t mon = {0};

    if (g_total_pool_size == 0 || g_zephyr_heap.heap == NULL) {
        return mon;
    }

    size_t alloc_bytes = 0;
    size_t free_bytes = 0;
    get_alloc_info(g_zephyr_heap.heap, &alloc_bytes, &free_bytes);

    mon.total_size = g_total_pool_size;
    mon.free_size = free_bytes;
    mon.used_size = g_total_pool_size - free_bytes;

    uint32_t total_rate = (uint32_t)mon.used_size * 10000U / (uint32_t)g_total_pool_size;
    int int_part = (int)(total_rate / 100);
    int dec_part = (int)(total_rate % 100);
    mon.used_rate = (size_t)((int_part << 8) | (dec_part & 0xFF));

    return mon;
}
