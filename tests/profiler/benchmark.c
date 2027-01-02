/* tests/profiler/benchmark.c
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

#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include <sgl.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static LARGE_INTEGER freq;
#else
#include <time.h>
#endif

enum { W = 240, H = 128, N = 3000 };
static sgl_color_t frame[H][W];
static uint64_t total;

/**
 * @brief Read a monotonic host clock for both timing paths.
 * @return Low 32 bits of elapsed microseconds.
 */
static uint32_t micros(void)
{
#ifdef _WIN32
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (uint32_t)((t.QuadPart / freq.QuadPart) * 1000000 +
                      (t.QuadPart % freq.QuadPart) * 1000000 / freq.QuadPart);
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 1000000ULL + t.tv_nsec / 1000);
#endif
}

/**
 * @brief Copy each submitted slice to a simulated LCD for independent checks.
 * @param a Inclusive destination bounds.
 * @param src Packed pixel rows.
 * @return None.
 */
static void flush(sgl_area_t *a, sgl_color_t *src)
{
    unsigned w = a->x2 - a->x1 + 1;
    for (int y = a->y1; y <= a->y2; ++y) {
        memcpy(&frame[y][a->x1], src, w * sizeof(*src));
        src += w;
        total += w;
    }
    sgl_fbdev_flush_ready();
}

/**
 * @brief Exercise text, line series, RGB565 blits and a small dirty rectangle.
 * @param argc Argument count.
 * @param argv Pass active to start sampling.
 * @return Zero on success, nonzero on initialization or accounting errors.
 */
int main(int argc, char **argv)
{
#ifdef _WIN32
    QueryPerformanceFrequency(&freq);
#endif
    static sgl_color_t lines[W * 16];
    sgl_fbinfo_t lcd = {
        .xres = W, .yres = H, .flush_area = flush, .buffer = {lines, NULL}, .buffer_size = W * 16};
    if (sgl_fbdev_register(&lcd) || sgl_init()) {
        return 1;
    }
    sgl_set_system_font(&song23);
    char buf[16];
    int32_t points[32];
    for (int i = 0; i < 32; ++i) {
        points[i] = i * 17 % 95;
    }
    static uint16_t bitmap[48 * 48];
    for (int i = 0; i < 48 * 48; ++i) {
        bitmap[i] = (uint16_t)(i * 31);
    }
    sgl_pixmap_t pix = {
        .width = 48, .height = 48, .format = SGL_PIXMAP_FMT_RGB565, .bitmap.array = (const uint8_t *)bitmap};
    sgl_obj_t *label = sgl_label_create(sgl_screen_act());
    sgl_label_set_font(label, &song23);
    sgl_label_set_text_buffer(label, buf, sizeof(buf));
    sgl_label_set_text_fmt(label, "%d", 100);
    sgl_obj_set_size(label, 80, 32);
    sgl_obj_t *chart = sgl_linechart_create(sgl_screen_act());
    sgl_obj_set_size(chart, 180, 92);
    sgl_obj_set_pos(chart, 0, 36);
    sgl_linechart_set_series_count(chart, 1);
    sgl_linechart_set_series_y_array(chart, 0, points, 32);
    sgl_obj_t *image = sgl_img_create(sgl_screen_act());
    sgl_img_set_pixmap(image, &pix);
    sgl_obj_set_size(image, 48, 48);
    sgl_obj_set_pos(image, 188, 0);
    sgl_task_handler_sync();
    /* Each row has a literal red pixel followed by 47 repeats. */
    static uint8_t qoi[13 + 96 + 48 * 4] = {0, 0, 48, 0, 48, 0, 0, 0, 96};
    for (int y = 0; y < 48; ++y) {
        qoi[14 + 2 * y] = 4 * y;
        qoi[109 + 4 * y] = 0xfe;
        qoi[110 + 4 * y] = 0xf8;
        qoi[112 + 4 * y] = 0xc0 + 46;
    }
    sgl_pixmap_t packed = {.width = 48, .height = 48, .format = SGL_PIXMAP_FMT_QOI_RGB565, .bitmap.array = qoi};
    const char *cases[] = {"label", "linechart", "image", "dirty", "qoi"};
    for (int k = 0; k < 5; ++k) {
        if (k == 4) {
            sgl_img_set_pixmap(image, &packed);
        }
        total = 0;
#if CONFIG_SGL_PROFILER
        bool active = argc > 1 && !strcmp(argv[1], "active");
        if (active && !sgl_profiler_start(micros, 33333)) {
            return 2;
        }
#endif
        uint32_t begin = micros();
        for (int i = 0; i < N; ++i) {
            if (k == 0) {
                sgl_label_set_text_fmt(label, "%d", 100 + i % 900);
            }
            if (k == 1) {
                points[i % 32] = (i * 13) % 97;
                sgl_obj_set_dirty(chart);
            }
            if (k == 2 || k == 4) {
                sgl_obj_set_dirty(image);
            }
            if (k == 3) {
                sgl_area_t a = {.x1 = 200, .x2 = 215, .y1 = 80, .y2 = 95};
                sgl_dirty_area_push(&a);
            }
            sgl_task_handler_sync();
        }
        uint32_t elapsed = micros() - begin, hash = 2166136261u;
        for (size_t j = 0; j < sizeof(frame); ++j) {
            hash = (hash ^ ((unsigned char *)frame)[j]) * 16777619u;
        }
        if (k == 4 && sizeof(sgl_color_t) == 2) {
            uint16_t rgb;
            memcpy(&rgb, &frame[47][235], sizeof(rgb));
            if (rgb != 0xf800) {
                return 4;
            }
        }
        printf("%s,%u,%llu,%08x", cases[k], (unsigned)elapsed, (unsigned long long)total, (unsigned)hash);
#if CONFIG_SGL_PROFILER
        sgl_profiler_stats_t s;
        if (active) {
            if (!sgl_profiler_read(&s) || s.completed_frames != N || s.pixels != total || s.objects != 4) {
                return 3;
            }
            printf(",%u,%u,%u,%u", (unsigned)s.draw_us, (unsigned)s.flush_us, (unsigned)s.heap_peak,
                   (unsigned)s.flushes);
        }
#endif
        puts("");
    }
    return 0;
}
