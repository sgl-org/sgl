/* source/include/sgl_profiler.h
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
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */


#ifndef SGL_PROFILER_H
#define SGL_PROFILER_H

#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif

/* All counters describe the interval since start. Read at least once per
 * interval and restart before any 32-bit count wraps. */
typedef struct {
    uint32_t elapsed_us;
    uint32_t submitted_frames;
    uint32_t completed_frames;
    uint32_t dirty_areas;
    uint64_t pixels;
    uint32_t flushes;
    uint32_t completed_flushes;
    uint32_t draw_us;
    uint32_t wait_us;
    uint32_t flush_us;
    uint32_t max_frame_us;
    uint32_t over_budget;
    uint32_t heap_used;
    uint32_t heap_peak;
    uint32_t objects;
} sgl_profiler_stats_t;

/**
 * @brief Compute completed GUI frames per second, rounded to tenths.
 * @param stats Snapshot from sgl_profiler_read().
 * @return FPS multiplied by ten, zero for an empty time interval.
 * @note This optional calculation is outside the renderer and is not panel VSYNC.
 */
static inline uint32_t sgl_profiler_fps_x10(const sgl_profiler_stats_t *stats)
{
    return stats->elapsed_us ?
        (uint32_t)(((uint64_t)stats->completed_frames * 10000000u + stats->elapsed_us / 2u) /
                   stats->elapsed_us) : 0;
}

/** Monotonic microseconds modulo 2^32. Must be safe in the flush-ready context. */
typedef uint32_t (*sgl_profiler_clock_t)(void);

/**
 * @brief Start a new interval after SGL initialization, or stop with a null clock.
 * @param clock_us Non-blocking timer shared by GUI and completion callbacks.
 * @param budget_us Flag completed frames exceeding this duration, zero disables it.
 * @return False if a profiled transfer is outstanding. The interval is preserved.
 * @note Call between task iterations with transfers drained, never inside a callback.
 */
bool sgl_profiler_start(sgl_profiler_clock_t clock_us, uint32_t budget_us);

/**
 * @brief Read cumulative totals and sample the active tree and allocator.
 * @param out Caller storage for a snapshot.
 * @return False if disabled at runtime or out is null.
 * @note GUI thread only, between task iterations. Pending transfers count on completion.
 */
bool sgl_profiler_read(sgl_profiler_stats_t *out);

/**
 * @brief Record a heap sample, including allocations released before the next read.
 * @param used Bytes used by the allocator, including its metadata.
 * @return None.
 * @note Optional hook for custom allocators. Call from the GUI thread only.
 */
void sgl_profiler_heap_sample(uint32_t used);

/* Internal hooks for the renderer and the existing flush-ready handshake. */
uint32_t sgl_profiler_now(void);
void sgl_profiler_area(void);
void sgl_profiler_wait(uint32_t start);
void sgl_profiler_submit(uint8_t index, uint32_t start, uint32_t pixels);
void sgl_profiler_ready(uint8_t index);
void sgl_profiler_end(void);

#ifdef __cplusplus
}
#endif
#endif
