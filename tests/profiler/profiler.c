/* tests/profiler/profiler.c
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

#include <sgl.h>
#include <sgl_mm.h>
#undef NDEBUG
#include <assert.h>
#include <string.h>

static bool async_mode;
static unsigned release_in;
static uint32_t now, blocks, pixels;

/**
 * @brief Simulate a wrapping microsecond timer with a deterministic read cost.
 * @return Current counter followed by a one-microsecond increment.
 */
static uint32_t clock_us(void)
{
    uint32_t t = now++;
    if (release_in && !--release_in) {
        now += 20;
        sgl_fbdev_flush_ready();
    }
    return t;
}

/**
 * @brief Account pixels independently and optionally delay the ready handshake.
 * @param area Submitted rectangle.
 * @param src Rendered pixels.
 * @return None.
 */
static void flush(sgl_area_t *area, sgl_color_t *src)
{
    assert(src);
    ++blocks;
    pixels += (area->x2 - area->x1 + 1) * (area->y2 - area->y1 + 1);
    if (!async_mode) {
        now += 9;
        sgl_fbdev_flush_ready();
    }
}

/**
 * @brief Exercise the real renderer with synchronous or deferred completions.
 * @param argc Argument count.
 * @param argv Mode name.
 * @return Zero if all measurements agree.
 */
int main(int argc, char **argv)
{
    enum { W = 64, H = 32 };
    static sgl_color_t a[W * H / 2], b[W * H / 2];
    assert(argc == 2);
    async_mode = !strcmp(argv[1], "async");
    sgl_fbinfo_t lcd = {.xres = W,
                        .yres = H,
                        .flush_area = flush,
                        .buffer = {a, async_mode ? b : NULL},
                        .buffer_size = W * H / 2};
    sgl_profiler_stats_t stats;
    assert(!sgl_fbdev_register(&lcd) && !sgl_init());
    assert(!sgl_profiler_read(&stats));
    now = UINT32_MAX - 4;
    assert(sgl_profiler_start(clock_us, 15));
    sgl_obj_set_dirty(sgl_screen_act());
    sgl_task_handler_sync();
    assert(sgl_profiler_read(&stats));
    assert(stats.dirty_areas == 1 && stats.submitted_frames == 1);
    assert(stats.objects == 1 && stats.wait_us == 0 && stats.draw_us == 2);
    assert(blocks == 2 && pixels == W * H && stats.pixels == pixels && stats.flushes == blocks);
    if (async_mode) {
        assert(!stats.completed_flushes && !stats.completed_frames);
        assert(!sgl_profiler_start(NULL, 0));
        now += 20;
        sgl_fbdev_flush_ready();
        assert(sgl_profiler_read(&stats) && stats.completed_flushes == 1 && !stats.completed_frames);
        now += 10;
        sgl_fbdev_flush_ready();
    }
    assert(sgl_profiler_read(&stats));
    assert(stats.completed_frames == 1 && stats.completed_flushes == 2);
    assert(stats.over_budget == 1 && stats.max_frame_us > 15 && stats.max_frame_us < 100);
    if (!async_mode) {
        assert(stats.flush_us == 20);
    }
    sgl_task_handler_sync();
    assert(sgl_profiler_read(&stats) && stats.submitted_frames == 1);
    assert(sgl_profiler_start(clock_us, 0));
    size_t used = sgl_mm_get_monitor().used_size;
    void *p = sgl_malloc(512);
    assert(p);
    p = sgl_realloc(p, 1024);
    assert(p);
    size_t peak = sgl_mm_get_monitor().used_size;
    sgl_free(p);
    sgl_area_t area = {.x1 = 2, .y1 = 4, .x2 = 8, .y2 = 6};
    sgl_dirty_area_push(&area);
    sgl_task_handler_sync();
    if (async_mode) {
        sgl_fbdev_flush_ready();
    }
    assert(sgl_profiler_read(&stats));
    assert(stats.heap_peak == peak && stats.heap_used == used && peak >= used + 1024);
    assert(stats.pixels == 21 && stats.completed_frames == 1 && !stats.over_budget);
    assert(stats.elapsed_us < 100 && stats.flushes == 1);
    if (async_mode) {
        assert(sgl_profiler_start(clock_us, 0));
        for (int i = 0; i < 2; ++i) {
            sgl_dirty_area_push(&area);
            sgl_task_handler_sync();
        }
        assert(sgl_profiler_read(&stats) && stats.submitted_frames == 2 && !stats.completed_frames);
        sgl_fbdev_flush_ready();
        assert(sgl_profiler_read(&stats) && stats.completed_frames == 1);
        sgl_fbdev_flush_ready();
        assert(sgl_profiler_read(&stats) && stats.completed_frames == 2 && stats.pixels == 42);
        for (int i = 0; i < 2; ++i) {
            sgl_dirty_area_push(&area);
            sgl_task_handler_sync();
        }
        /* Complete the first transfer during the wait-start timer read. */
        release_in = 2;
        sgl_dirty_area_push(&area);
        sgl_task_handler_sync();
        sgl_fbdev_flush_ready();
        sgl_fbdev_flush_ready();
        assert(sgl_profiler_read(&stats) && stats.completed_frames == 5 && stats.wait_us == 22);
    }
    stats.elapsed_us = 1000000;
    stats.completed_frames = 30;
    assert(sgl_profiler_fps_x10(&stats) == 300);
    assert(sgl_profiler_start(NULL, 0) && !sgl_profiler_read(&stats));
    return 0;
}
