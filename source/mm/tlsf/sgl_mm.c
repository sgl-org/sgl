/* source/mm/tlsf/sgl_mm.c
 *
 * MIT License
 *
 * Copyright(c) 2023-present All contributors of SGL
 * Document reference link: https://sgl-docs.readthedocs.io
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS OR CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
 * ON THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "tlsf.h"
#include <stdint.h>
#include <sgl_mm.h>
#include <sgl_log.h>
#include <sgl_cfgfix.h>

/* Compile-time check of memory pool size range (must match constants inside tlsf.c) */
#if (CONFIG_SGL_TLSF_INDEX_MAX) < 8 || (CONFIG_SGL_TLSF_INDEX_MAX) > \
    ((UINTPTR_MAX > 0xFFFFFFFFu) ? 63 : 31)
#error "tlsf: CONFIG_SGL_TLSF_INDEX_MAX out of range (8..31 for 32-bit, 8..63 for 64-bit)"
#endif

/* TLSF_64BIT is not enabled in tlsf.c, so ALIGN_SIZE_LOG2 is fixed to 2; SL_INDEX_COUNT_LOG2 is 5 */
#define SGL_TLSF_ALIGN_SIZE_LOG2 2
#define SGL_TLSF_FL_INDEX_SHIFT  (5 + SGL_TLSF_ALIGN_SIZE_LOG2)
#define SGL_TLSF_FL_INDEX_COUNT  ((CONFIG_SGL_TLSF_INDEX_MAX) - SGL_TLSF_FL_INDEX_SHIFT + 1)

#if UINTPTR_MAX > 0xFFFFFFFFu
#define SGL_TLSF_PTR_SIZE 8
/* sizeof(control_t): 32(block_null) + 4(fl_bitmap) + 4*F(sl_bitmap) + 8-byte alignment padding + 32*8*F(blocks) */
#define SGL_TLSF_CONTROL_SIZE \
    ((36 + 260 * SGL_TLSF_FL_INDEX_COUNT) + (((SGL_TLSF_FL_INDEX_COUNT) & 1) ? 0 : 4))
#else
#define SGL_TLSF_PTR_SIZE 4
/* sizeof(control_t): 16(block_null) + 4(fl_bitmap) + 4*F(sl_bitmap) + 32*4*F(blocks) */
#define SGL_TLSF_CONTROL_SIZE (20 + 132 * SGL_TLSF_FL_INDEX_COUNT)
#endif

#define SGL_TLSF_POOL_OVERHEAD  (2 * SGL_TLSF_PTR_SIZE) /* tlsf_pool_overhead() */
#define SGL_TLSF_BLOCK_SIZE_MIN (3 * SGL_TLSF_PTR_SIZE) /* tlsf_block_size_min() */
#define SGL_TLSF_BLOCK_SIZE_MAX (1ULL << (CONFIG_SGL_TLSF_INDEX_MAX))

/* Minimum: control structure + pool overhead + minimum block */
#define SGL_TLSF_MIN_POOL_SIZE \
    (SGL_TLSF_CONTROL_SIZE + SGL_TLSF_POOL_OVERHEAD + SGL_TLSF_BLOCK_SIZE_MIN)
/* Maximum: the largest block in the pool must be strictly smaller than block_size_max (equal maps to an out-of-range fl index) */
#define SGL_TLSF_MAX_POOL_SIZE \
    (SGL_TLSF_CONTROL_SIZE + SGL_TLSF_POOL_OVERHEAD + SGL_TLSF_BLOCK_SIZE_MAX - 1)

#if (CONFIG_SGL_HEAP_MEMORY_SIZE) < SGL_TLSF_MIN_POOL_SIZE
#error "tlsf: CONFIG_SGL_HEAP_MEMORY_SIZE is too small for TLSF control structure and minimum block; increase heap size or check CONFIG_SGL_TLSF_INDEX_MAX"
#endif

#if (CONFIG_SGL_HEAP_MEMORY_SIZE) > SGL_TLSF_MAX_POOL_SIZE
#error "tlsf: CONFIG_SGL_HEAP_MEMORY_SIZE is too large for CONFIG_SGL_TLSF_INDEX_MAX (pool block must be smaller than 1 << CONFIG_SGL_TLSF_INDEX_MAX); reduce heap size or define a larger CONFIG_SGL_TLSF_INDEX_MAX"
#endif

static tlsf_t mem_tlsf;
static size_t g_total_pool_size = 0;

typedef struct {
    size_t free_bytes;
} tlsf_walk_ctx_t;

static void tlsf_walk_callback(void* ptr, size_t size, int used, void* user)
{
    SGL_UNUSED(ptr);
    tlsf_walk_ctx_t* ctx = (tlsf_walk_ctx_t*)user;
    if (!used) {
        ctx->free_bytes += size;
    }
}

/**
 * @brief  initialize memory pool
 */
void sgl_mm_init(void *mem_start, size_t len)
{
    mem_tlsf = tlsf_create_with_pool(mem_start, len);
    g_total_pool_size = len;
}

/**
 * @brief  add memory pool
 */
void sgl_mm_add_pool(void *mem_start, size_t len)
{
    tlsf_add_pool(mem_tlsf, mem_start, len);
    g_total_pool_size += len;
}

void* sgl_malloc(size_t size)
{
    void *ret = tlsf_malloc(mem_tlsf, size);
    if(ret == NULL) {
        SGL_LOG_ERROR("out of memory");
    }
    return ret;
}

void* sgl_realloc(void *p, size_t size)
{
    void *ret = tlsf_realloc(mem_tlsf, p, size);
    if(ret == NULL) {
        SGL_LOG_ERROR("out of memory");
    }
    return ret;
}

void sgl_free(void *p)
{
    tlsf_free(mem_tlsf, p);
}

sgl_mm_monitor_t sgl_mm_get_monitor(void)
{
    static sgl_mm_monitor_t monitor;
    tlsf_walk_ctx_t ctx = {0};
    int integer, decimal;

    if (mem_tlsf == NULL || g_total_pool_size == 0) {
        return monitor;
    }

    tlsf_walk_pool(tlsf_get_pool(mem_tlsf), tlsf_walk_callback, &ctx);

    monitor.total_size = g_total_pool_size;
    monitor.free_size = ctx.free_bytes;
    monitor.used_size = g_total_pool_size - ctx.free_bytes;

    integer = (monitor.used_size * 100) / monitor.total_size;
    decimal = ((monitor.used_size * 10000) / monitor.total_size) % 100;
    monitor.used_rate = (integer << 8) | (decimal & 0xFF);

    return monitor;
}
