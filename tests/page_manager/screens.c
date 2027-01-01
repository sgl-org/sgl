/* tests/page_manager/screens.c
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
#include <stdio.h>
#undef NDEBUG
#include <assert.h>

void sgl_page_manager_example(void);
void sgl_page_manager_example_poll(void);

static unsigned flushes;
static size_t minimum_free = SIZE_MAX;

/**
 * @brief Consume a pixel block synchronously.
 * @param area Updated rectangle.
 * @param pixels Rendered data.
 * @return None.
 */
static void flush(sgl_area_t *area, sgl_color_t *pixels)
{
    assert(area && pixels);
    ++flushes;
    sgl_fbdev_flush_ready();
}

/**
 * @brief Dispatch input and sample memory before deferred collection.
 * @return None.
 */
static void step(void)
{
    sgl_tick_inc(20);
    sgl_task_handler();
    size_t available = sgl_mm_get_monitor().free_size;
    if (available < minimum_free) {
        minimum_free = available;
    }
    sgl_page_manager_example_poll();
}

/**
 * @brief Exercise hit testing, press, release and click through the real event queue.
 * @param y Center of the desired button.
 * @return Active page after dispatch.
 */
static sgl_obj_t *click(int16_t y)
{
    sgl_event_pos_input(40, y, true);
    step();
    sgl_event_pos_input(40, y, false);
    step();
    step();
    return sgl_screen_act();
}

/**
 * @brief Verify cached return, deferred collection and stable heap at home.
 * @return Zero on success. Failed assertions abort the test.
 */
int main(void)
{
    static sgl_color_t lines[320 * 10];
    sgl_fbinfo_t lcd = {.xres = 320,
                        .yres = 240,
                        .flush_area = flush,
                        .buffer = {lines, NULL},
                        .buffer_size = sizeof(lines) / sizeof(lines[0])};
    assert(!sgl_fbdev_register(&lcd) && !sgl_init());
    sgl_set_system_font(&song23);
    sgl_page_manager_example();
    step();
    sgl_obj_t *home = sgl_screen_act();
    size_t baseline = 0;
    for (unsigned i = 0; i < 101; ++i) {
        unsigned before = flushes;
        sgl_obj_t *setup = click(36);
        assert(setup && setup != home);
        sgl_obj_t *review = click(36);
        assert(review && review != home && review != setup);
        assert(click(36) == setup);
        assert(click(96) == home);
        assert(flushes > before);
        size_t available = sgl_mm_get_monitor().free_size;
        if (!i) {
            baseline = available;
        }
        assert(available == baseline);
    }
    printf("404 clicks, %u flushes, free at home %lu, minimum sampled free %lu\n", flushes,
           (unsigned long)baseline, (unsigned long)minimum_free);
    return 0;
}
