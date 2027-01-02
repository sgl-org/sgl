/* source/components/profiler/sgl_profiler.c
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


#include <sgl_cfgfix.h>
#if CONFIG_SGL_PROFILER
#include <sgl_core.h>
#include <sgl_mm.h>
#include <string.h>

typedef struct {
    uint32_t sent, frame_start;
    volatile uint32_t duration_plus_one;
    bool pending, last;
} transfer_t;

static struct {
    sgl_profiler_clock_t clock;
    sgl_profiler_stats_t stats;
    transfer_t slots[2];
    uint32_t start, budget, frame_start;
    uint8_t last_slot;
    bool drawing;
} profile;

/**
 * @brief Account for a completed transfer once, from GUI context only.
 * @param slot Buffer record, retained until completion or reuse.
 * @return None.
 */
static void collect(transfer_t *slot)
{
    uint32_t duration = slot->duration_plus_one;
    if (!slot->pending || !duration) {
        return;
    }
    --duration;
    slot->pending = false;
    profile.stats.completed_flushes++;
    profile.stats.flush_us += duration;
    if (slot->last) {
        uint32_t frame = slot->sent - slot->frame_start + duration;
        profile.stats.completed_frames++;
        if (frame > profile.stats.max_frame_us) {
            profile.stats.max_frame_us = frame;
        }
        if (profile.budget && frame > profile.budget) {
            profile.stats.over_budget++;
        }
    }
}

/**
 * @brief Use the configured clock without requiring a platform timer.
 * @return Microseconds modulo 2^32, or zero when stopped.
 */
uint32_t sgl_profiler_now(void)
{
    return profile.clock ? profile.clock() : 0;
}

bool sgl_profiler_start(sgl_profiler_clock_t clock_us, uint32_t budget_us)
{
    collect(&profile.slots[0]);
    collect(&profile.slots[1]);
    if (profile.drawing || profile.slots[0].pending || profile.slots[1].pending) {
        return false;
    }
    memset(&profile, 0, sizeof(profile));
    if (clock_us) {
        profile.clock = clock_us;
        profile.budget = budget_us;
        sgl_profiler_heap_sample(sgl_mm_get_monitor().used_size);
        profile.start = clock_us();
    }
    return true;
}

void sgl_profiler_heap_sample(uint32_t used)
{
    if (profile.clock && used > profile.stats.heap_peak) {
        profile.stats.heap_peak = used;
    }
}

bool sgl_profiler_read(sgl_profiler_stats_t *out)
{
    if (!profile.clock || !out || profile.drawing) {
        return false;
    }
    collect(&profile.slots[0]);
    collect(&profile.slots[1]);
    profile.stats.elapsed_us = profile.clock() - profile.start;
    profile.stats.heap_used = sgl_mm_get_monitor().used_size;
    sgl_profiler_heap_sample(profile.stats.heap_used);
    *out = profile.stats;

    /* Count the active page and its descendants only at snapshot time. */
    const sgl_obj_t *root = sgl_screen_act();
    const sgl_obj_t *obj = root;
    while (obj) {
        out->objects++;
        if (obj->child) {
            obj = obj->child;
            continue;
        }
        while (obj != root && !obj->sibling) {
            obj = obj->parent;
        }
        obj = obj == root ? NULL : obj->sibling;
    }
    return true;
}

/**
 * @brief Count each accepted dirty rectangle once, before slicing.
 * @return None.
 */
void sgl_profiler_area(void)
{
    if (profile.clock) {
        if (!profile.drawing) {
            profile.frame_start = profile.clock();
            profile.drawing = true;
        }
        profile.stats.dirty_areas++;
    }
}

/**
 * @brief Add time blocked waiting for a reusable framebuffer.
 * @param start Timestamp at the start of the wait.
 * @return None.
 */
void sgl_profiler_wait(uint32_t start)
{
    if (profile.clock) {
        profile.stats.wait_us += profile.clock() - start;
    }
}

/**
 * @brief Record one slice before entering the flush path.
 * @param index Buffer selected by SGL, 0 or 1.
 * @param start Time immediately before drawing.
 * @param pixels Actual slice area including any alignment padding.
 * @return None.
 */
void sgl_profiler_submit(uint8_t index, uint32_t start, uint32_t pixels)
{
    if (!profile.clock) {
        return;
    }
    transfer_t *slot = &profile.slots[index];
    uint32_t now = profile.clock();
    collect(slot);
    profile.stats.draw_us += now - start;
    profile.stats.pixels += pixels;
    profile.stats.flushes++;
    profile.last_slot = index;
    slot->last = false;
    slot->duration_plus_one = 0;
    slot->sent = now;
    slot->pending = true;
}

/**
 * @brief Publish completion before the driver marks the buffer reusable.
 * @param index Slot determined by the existing FIFO flush-ready protocol.
 * @return None.
 * @note May run in an ISR. Only the GUI thread updates aggregate counters.
 */
void sgl_profiler_ready(uint8_t index)
{
    transfer_t *slot = &profile.slots[index];
    if (profile.clock && slot->pending && !slot->duration_plus_one) {
        slot->duration_plus_one = profile.clock() - slot->sent + 1u;
    }
}

/**
 * @brief Mark the last submitted block of a nonempty task iteration.
 * @return None.
 */
void sgl_profiler_end(void)
{
    if (profile.drawing) {
        transfer_t *slot = &profile.slots[profile.last_slot];
        slot->last = true;
        slot->frame_start = profile.frame_start;
        profile.stats.submitted_frames++;
        profile.drawing = false;
    }
}
#endif
