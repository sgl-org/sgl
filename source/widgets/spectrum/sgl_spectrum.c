/* source/widgets/spectrum/sgl_spectrum.c
 *
 * MIT License
 *
 * Copyright(c) 2023-present All contributors of SGL
 * Document reference link: docs directory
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

#include <sgl_core.h>
#include <sgl_anim.h>
#include <sgl_draw.h>
#include <sgl_math.h>
#include <sgl_log.h>
#include <sgl_mm.h>
#include <sgl_cfgfix.h>
#include <string.h>
#include "sgl_spectrum.h"

/* displayed bars chase the pushed targets at this speed, in Q8 pixels per
 * millisecond (64 -> 0.25 px/ms, i.e. 250 px/s). The easing runs from the
 * widget's own animation with a time delta, so the motion stays smooth no
 * matter how often (or rarely) the caller pushes new values. */
#define SGL_SPECTRUM_TRACK_SPEED_Q8     (64)

/* the floating peak cap drops this many times slower than the bars, so the
 * hold line stays visible after the bar underneath has already fallen (2 =
 * half the bar speed) */
#define SGL_SPECTRUM_HAT_FALL_DIV       (2)

static inline void sgl_spectrum_span_set(sgl_color_t *d, int n, sgl_color_t c)
{
    for (; n > 0; n--, d++) {
        *d = c;
    }
}

static inline void sgl_spectrum_span_cut(sgl_color_t *d, int n, int cut, sgl_color_t c)
{
    int mid = n - cut * 2;

    if (mid <= 0) {
        return;
    }
    d += cut;
    sgl_spectrum_span_set(d, mid, c);
}

static void sgl_spectrum_layout(sgl_spectrum_t *spectrum)
{
    sgl_obj_t *obj = &spectrum->obj;
    int16_t w = sgl_obj_get_width(obj);
    int16_t n = (int16_t)spectrum->bar_num;
    int16_t gap = (int16_t)spectrum->bar_gap;
    int16_t widths[SGL_SPECTRUM_BAR_MAX];
    int16_t x, i;

    spectrum->bar_height = (uint16_t)sgl_obj_get_height(obj);

    if (n <= 0 || w <= 0) {
        spectrum->bar_width = 0;
        spectrum->layout_x  = obj->coords.x1;
        return;
    }

    /* shrink an over-wide gap until every bar keeps at least 1 px */
    while (gap > 1 && (w - (n - 1) * gap) / n < 1) {
        gap--;
    }
    if (gap < 0) {
        gap = 0;
    }

    /* even split with Bresenham remainder distribution */
    sgl_split_len_avg(w, n, gap, widths);

    spectrum->bar_gap    = (uint8_t)gap;
    spectrum->bar_width  = (uint8_t)widths[0];
    spectrum->layout_x   = obj->coords.x1;

    /* cache the left x and width of every bar */
    x = obj->coords.x1;
    for (i = 0; i < n; i++) {
        spectrum->bar_w[i] = (uint8_t)widths[i];
        if (widths[i] > spectrum->bar_width) {
            spectrum->bar_width = (uint8_t)widths[i];
        }
        spectrum->bar_x[i] = x;
        x += widths[i] + gap;
    }

    /* centre the row: slack = right margin (x already includes the trailing
     * gap), shift every bar by half of it */
    if (spectrum->align_center) {
        int16_t slack = (int16_t)((obj->coords.x2 + 1) - x + gap);
        if (slack > 1) {
            int16_t off = (int16_t)(slack / 2);
            for (i = 0; i < n; i++) {
                spectrum->bar_x[i] += off;
            }
        }
    }
}

static inline void sgl_spectrum_check_layout(sgl_spectrum_t *spectrum)
{
    if (spectrum->bar_height != (uint16_t)sgl_obj_get_height(&spectrum->obj) ||
        spectrum->layout_x != spectrum->obj.coords.x1) {
        sgl_spectrum_layout(spectrum);
    }
}

static void sgl_spectrum_build_round_cut(uint8_t r, uint8_t *cut)
{
    for (int row = 0; row < SGL_SPECTRUM_ROUND_MAX; row++) {
        if (row >= r) {
            cut[row] = 0;
            continue;
        }
        /* dy from the cap top; quarter circle: cut = r - sqrt(r^2 - dy^2) */
        int dy = r - row - 1;
        int dx = (int)sgl_sqrt((uint32_t)(sgl_pow2(r) - sgl_pow2(dy)));
        int c  = r - dx;

        cut[row] = (uint8_t)(c > 0 ? c : 0);
    }
}

static inline uint8_t sgl_spectrum_effective_radius(const sgl_spectrum_t *spectrum)
{
    uint8_t r = spectrum->round_radius;
    uint8_t half = (uint8_t)(spectrum->bar_width / 2);

    return (r > half) ? half : r;
}

static void sgl_spectrum_update_bar_colors(sgl_spectrum_t *spectrum)
{
    int n = spectrum->bar_num;

    if (!(spectrum->bar_mode & SGL_SPECTRUM_MODE_HGRADIENT) || n <= 0) {
        return;
    }
    if (n == 1) {
        spectrum->bar_colors[0] = spectrum->bar_color;
        return;
    }
    for (int i = 0; i < n; i++) {
        uint32_t f = ((uint32_t)i * 255u) / (uint32_t)(n - 1);
        spectrum->bar_colors[i] = sgl_color_mixer(spectrum->bar_color_low, spectrum->bar_color, (uint8_t)f);
    }
}

static inline sgl_color_t sgl_spectrum_row_color(const sgl_spectrum_t *spectrum, int h, int from_top)
{
    uint32_t f;

    if (h <= 1) {
        return spectrum->bar_color;
    }
    /* map each bar's own height to the full color range so short bars show
     * the same top-to-bottom gradient as tall ones, not just a slice of it */
    f = ((uint32_t)from_top * 255u) / (uint32_t)(h - 1);
    if (f > 255u) {
        f = 255u;
    }
    return sgl_color_mixer(spectrum->bar_color_low, spectrum->bar_color, (uint8_t)f);
}

static inline void sgl_spectrum_draw_row(sgl_surf_t *surf, const sgl_spectrum_t *spectrum,
                                         int16_t x, int16_t y, int16_t width,
                                         uint8_t cut, sgl_color_t color)
{
    int16_t x1 = sgl_max(x, surf->x1);
    int16_t x2 = (int16_t)sgl_min((int32_t)x + width - 1, (int32_t)surf->x2);
    SGL_UNUSED(spectrum);

    if (x1 > x2) {
        return;
    }

    sgl_color_t *dst = sgl_surf_get_buf(surf, x1 - surf->x1, y - surf->y1);
    int n = x2 - x1 + 1;

    if (cut > 0) {
        /* shift the corner cut when the row is clipped from the left */
        int left_cut = cut - (x1 - x);
        sgl_spectrum_span_cut(dst, n, left_cut < 0 ? 0 : left_cut, color);
    }
    else {
        sgl_spectrum_span_set(dst, n, color);
    }
}

static void sgl_spectrum_draw_bar(sgl_surf_t *surf, const sgl_spectrum_t *spectrum, int i, const sgl_area_t *clip)
{
    int16_t x  = spectrum->bar_x[i];
    int16_t w  = spectrum->bar_w[i];
    int16_t y2 = spectrum->obj.coords.y2;
    int16_t h  = (int16_t)spectrum->bar_value[i];
    int16_t y1, y1c, y2c;
    uint8_t r, cap;
    sgl_color_t color, base;

    if (w <= 0 || h <= 0) {
        return;
    }

    r = sgl_spectrum_effective_radius(spectrum);
    if (r > w / 2) {
        r = (uint8_t)(w / 2);
    }

    y1  = y2 - h + 1;
    y1c = sgl_max(y1, clip->y1);
    y2c = sgl_min(y2, clip->y2);
    if (y1c > y2c) {
        return;
    }

    if (spectrum->bar_mode & SGL_SPECTRUM_MODE_BLOCK) {
        /* segmented LED style: light only the rows inside a block; rows are
         * counted from the bar bottom so the lit segments stack upward */
        int16_t step = (int16_t)spectrum->bar_hat_height + 1;
        sgl_color_t base = (spectrum->bar_mode & SGL_SPECTRUM_MODE_HGRADIENT)
                         ? spectrum->bar_colors[i]
                         : spectrum->bar_color;

        for (int16_t y = y1c; y <= y2c; y++) {
            int row = y2 - y;

            if (row % step >= spectrum->bar_hat_height) {
                continue;                       /* gap row */
            }
            color = spectrum->bar_gradient
                  ? sgl_spectrum_row_color(spectrum, h, y - y1)
                  : base;
            sgl_spectrum_draw_row(surf, spectrum, x, y, w, 0, color);
        }
        return;
    }

    /* solid bar: one span per row (the round-cut path keeps the top rows
     * narrower when a radius is set) */
    cap = (h > r) ? r : 0;
    base = (spectrum->bar_mode & SGL_SPECTRUM_MODE_HGRADIENT)
         ? spectrum->bar_colors[i]
         : spectrum->bar_color;

    for (int16_t y = y1c; y <= y2c; y++) {
        int from_top = y - y1;              /* 0 at the bar top           */
        uint8_t cut = (from_top < cap) ? spectrum->cut[from_top] : 0;

        color = spectrum->bar_gradient
              ? sgl_spectrum_row_color(spectrum, h, from_top)
              : base;
        sgl_spectrum_draw_row(surf, spectrum, x, y, w, cut, color);
    }
}

static void sgl_spectrum_draw_peak(sgl_surf_t *surf, const sgl_spectrum_t *spectrum, int i, const sgl_area_t *clip)
{
    int16_t h = (int16_t)spectrum->bar_peek[i];

    if (!(spectrum->bar_mode & SGL_SPECTRUM_MODE_HAT_FLAG)) {
        return;
    }

    int16_t x     = spectrum->bar_x[i];
    int16_t w     = spectrum->bar_w[i];
    int16_t y2    = spectrum->obj.coords.y2;
    uint8_t cap_h = spectrum->bar_hat_height ? spectrum->bar_hat_height : 3;
    /* with data the cap floats 1 px above the bar top; at zero it rests on
     * the baseline instead of disappearing, so the hold line stays visible */
    int16_t yb    = (h > 0) ? (int16_t)(y2 - h - 1) : y2;
    int16_t y1    = (int16_t)(yb - cap_h + 1);
    int16_t ys, ye;

    /* clip the cap rows, do NOT move the cap to the clip edge: moving yb
     * would paint a phantom cap on every bar at the bottom of a dirty slice */
    ys = sgl_max(y1, clip->y1);
    ye = sgl_min(yb, clip->y2);

    for (int16_t y = ys; y <= ye; y++) {
        sgl_spectrum_draw_row(surf, spectrum, x, y, w, 0, spectrum->bar_hat_color);
    }
}

/**
 * @brief advance one bar toward its easing target and decay target / cap
 * @param spectrum spectrum widget
 * @param i bar index
 * @param fall pixels the bar target drops this step
 * @param cap_fall pixels the peak cap drops this step (slower than the bar)
 * @param step_q8 easing step of the displayed bar, Q8 pixels
 * @param bar_old out: displayed height before the step
 * @param peek_old out: cap height before the step
 * @return true when the displayed bar or the cap changed
 * @note the target itself decays at `fall` so the old "the bars drop even
 *       without new data" behaviour is kept. The displayed value is eased
 *       toward the target at a fixed speed, which is what removes the
 *       visible stepping for any caller update period. The cap rides up
 *       attached to the bar and decays at `cap_fall` only once the bar has
 *       dropped below it, so it keeps floating above the bars.
 */
static inline bool sgl_spectrum_track_one(sgl_spectrum_t *spectrum, int16_t i,
                                          int32_t fall, int32_t cap_fall,
                                          int32_t step_q8,
                                          int16_t *bar_old, int16_t *peek_old)
{
    int32_t target = (int32_t)spectrum->bar_target[i];
    int32_t cur    = (int32_t)spectrum->bar_value[i];
    int32_t frac   = (int32_t)spectrum->bar_frac[i];
    int32_t peek   = (int32_t)spectrum->bar_peek[i];

    *bar_old  = (int16_t)cur;
    *peek_old = (int16_t)peek;

    /* decay the target so the bars drop when no new value is pushed */
    if (target > 0) {
        target -= fall;
        if (target < 0) {
            target = 0;
        }
        spectrum->bar_target[i] = (uint16_t)target;
    }

    /* ease the displayed bar toward the target at a fixed speed */
    if (cur < target) {
        frac += step_q8;
        while (frac >= 256 && cur < target) {
            frac -= 256;
            cur++;
        }
    }
    else if (cur > target) {
        frac -= step_q8;
        while (frac <= -256 && cur > target) {
            frac += 256;
            cur--;
        }
    }
    else {
        frac = 0;
    }
    if (cur == target) {
        frac = 0;
    }
    spectrum->bar_frac[i]  = (int16_t)frac;
    spectrum->bar_value[i] = (uint16_t)cur;

    /* peak cap: rides up attached to the bar; once the bar drops below it,
     * the cap holds and falls at the slower cap speed */
    if (peek > cur) {
        peek -= cap_fall;
        if (peek < cur) {
            peek = cur;
        }
    }
    else {
        peek = cur;                     /* bar reached the cap: stay glued */
    }
    spectrum->bar_peek[i] = (uint16_t)peek;

    return (cur != *bar_old || peek != *peek_old);
}

/**
 * @brief fixed looping animation callback, eases every bar toward its target
 *        and drops the targets and peak caps at a constant speed
 * @param anim animation object, anim->data is the spectrum object
 * @param value animation phase, 0..SGL_SPECTRUM_HAT_ANIM_RANGE
 * @return none
 * @note ONE animation owns the whole motion. sgl_spectrum_set_bar_value()
 *       only stores a target height (and can only raise the cap); this
 *       callback eases the displayed bars toward the targets and decays the
 *       targets / caps, so the bars keep dropping even when no value is
 *       pushed at all. path_cb only fires when the value changes, so the
 *       phase delta is a direct measure of elapsed time: both the easing
 *       and the decay speeds stay independent of the frame rate, and the
 *       bar motion is smooth for any caller update period.
 */
static void sgl_spectrum_hat_anim_cb(sgl_anim_t *anim, int32_t value)
{
    sgl_obj_t *obj = (sgl_obj_t *)anim->data;
    sgl_spectrum_t *spectrum = sgl_container_of(obj, sgl_spectrum_t, obj);
    int32_t delta = value - spectrum->hat_phase;
    int32_t fall = 0;
    int32_t cap_fall = 0;
    int32_t step_q8;
    int16_t top, i, bar_old, peek_old, highest;
    uint8_t cap_h;

    spectrum->hat_phase = value;
    if (delta < 0) {
        delta += SGL_SPECTRUM_HAT_ANIM_RANGE;      /* sawtooth wrapped */
    }
    if (delta <= 0 || spectrum->peak_fall == 0) {
        return;
    }

    /* one pixel falls every RANGE/peak_fall phase units; the accumulator
     * keeps the fractional part so a dropped frame does not slow it down */
    spectrum->hat_fall_acc += (uint32_t)delta * spectrum->peak_fall;
    while (spectrum->hat_fall_acc >= SGL_SPECTRUM_HAT_ANIM_RANGE) {
        spectrum->hat_fall_acc -= SGL_SPECTRUM_HAT_ANIM_RANGE;
        fall++;
    }

    /* the peak cap uses a second accumulator with a larger threshold, which
     * makes it drop SGL_SPECTRUM_HAT_FALL_DIV times slower than the bars */
    spectrum->hat_cap_acc += (uint32_t)delta * spectrum->peak_fall;
    while (spectrum->hat_cap_acc >= SGL_SPECTRUM_HAT_FALL_DIV * SGL_SPECTRUM_HAT_ANIM_RANGE) {
        spectrum->hat_cap_acc -= SGL_SPECTRUM_HAT_FALL_DIV * SGL_SPECTRUM_HAT_ANIM_RANGE;
        cap_fall++;
    }

    /* easing step of the displayed bars, Q8 pixels for the elapsed time */
    step_q8 = ((int32_t)SGL_SPECTRUM_TRACK_SPEED_Q8 * delta *
               SGL_SPECTRUM_HAT_ANIM_MS) / SGL_SPECTRUM_HAT_ANIM_RANGE;
    if (step_q8 < 1) {
        step_q8 = 1;
    }

    cap_h = spectrum->bar_hat_height ? spectrum->bar_hat_height : 3;
    top   = obj->coords.y2 - spectrum->bar_height;

    /* aggregate all bar changes into at most SGL_SPECTRUM_DIRTY_BAR_MAX
     * horizontal bands. Each band becomes one dirty rect whose height is
     * driven by the tallest bar changing inside it, so a large bar count
     * never floods the global dirty list with per-bar rects */
    int16_t bands = (spectrum->bar_num < SGL_SPECTRUM_DIRTY_BAR_MAX)
                  ? (int16_t)spectrum->bar_num : (int16_t)SGL_SPECTRUM_DIRTY_BAR_MAX;
    sgl_area_t band[SGL_SPECTRUM_DIRTY_BAR_MAX];
    bool band_dirty[SGL_SPECTRUM_DIRTY_BAR_MAX];

    for (i = 0; i < bands; i++) {
        band_dirty[i] = false;
        band[i].x1 = obj->coords.x1;
        band[i].x2 = obj->coords.x1;
        band[i].y1 = obj->coords.y2;
        band[i].y2 = obj->coords.y2;
    }

    for (i = 0; i < (int16_t)spectrum->bar_num; i++) {
        int16_t b, first, last, x2, y1;

        if (!sgl_spectrum_track_one(spectrum, i, fall, cap_fall, step_q8, &bar_old, &peek_old)) {
            continue;
        }

        /* union of the old and new bar/cap tops, stretched down to the bar
         * bottom: the bar moves in both directions and a vertical gradient
         * shifts with its height, so the whole column has to be repainted
         * to clear stale pixels */
        highest = sgl_max(bar_old, (int16_t)spectrum->bar_value[i]);
        highest = sgl_max(highest, peek_old);
        highest = sgl_max(highest, (int16_t)spectrum->bar_peek[i]);
        y1 = sgl_max(top, (int16_t)(obj->coords.y2 - highest - (int16_t)cap_h));

        b     = (int16_t)((int32_t)i * bands / spectrum->bar_num);
        first = (int16_t)((int32_t)b * spectrum->bar_num / bands);
        last  = (int16_t)((int32_t)(b + 1) * spectrum->bar_num / bands) - 1;
        if (last >= (int16_t)spectrum->bar_num) {
            last = (int16_t)spectrum->bar_num - 1;
        }
        x2 = (int16_t)(spectrum->bar_x[last] + spectrum->bar_w[last] - 1);

        if (!band_dirty[b]) {
            band_dirty[b] = true;
            band[b].x1 = spectrum->bar_x[first];
            band[b].x2 = x2;
            band[b].y1 = y1;
        }
        else if (y1 < band[b].y1) {
            band[b].y1 = y1;
        }
    }

    for (i = 0; i < bands; i++) {
        if (band_dirty[i]) {
            sgl_update_area(&band[i]);
        }
    }
}

/**
 * @brief create and start the widget-owned fall animation
 * @param spectrum spectrum widget
 * @return none
 * @note one animation lives as long as the widget does. It is allocated
 *       dynamically because sgl_reset() frees every animation in the pool.
 *       It drives both the bar fall and the peak-cap fall.
 */
static void sgl_spectrum_hat_anim_start(sgl_spectrum_t *spectrum)
{
    sgl_anim_t *anim = sgl_anim_create();

    if (anim == NULL) {
        SGL_LOG_ERROR("sgl_spectrum_create: hat animation alloc failed");
        return;
    }
    sgl_anim_set_data(anim, &spectrum->obj);
    sgl_anim_set_start_value(anim, 0);
    sgl_anim_set_end_value(anim, SGL_SPECTRUM_HAT_ANIM_RANGE);
    sgl_anim_set_act_duration(anim, SGL_SPECTRUM_HAT_ANIM_MS);
    sgl_anim_set_path(anim, sgl_spectrum_hat_anim_cb, SGL_ANIM_PATH_LINEAR);
    sgl_anim_start(anim, SGL_ANIM_REPEAT_LOOP);
    spectrum->hat_anim = anim;
}

static void sgl_spectrum_construct_cb(sgl_surf_t *surf, sgl_obj_t *obj, sgl_event_t *evt)
{
    sgl_spectrum_t *spectrum = sgl_container_of(obj, sgl_spectrum_t, obj);
    sgl_area_t clip;

    if (evt->type == SGL_EVENT_DESTROYED) {
        /* sgl_reset() or a caller may have removed it already - only free
         * the animation we still own */
        if (spectrum->hat_anim != NULL &&
            sgl_anim_get_by_obj(obj) == spectrum->hat_anim) {
            sgl_anim_delete(spectrum->hat_anim);
        }
        spectrum->hat_anim = NULL;
        return;
    }
    if (evt->type != SGL_EVENT_DRAW_MAIN) {
        return;
    }

    sgl_spectrum_check_layout(spectrum);

    /* clip against the surface slice, then against the object area */
    if (!sgl_area_clip((sgl_area_t *)surf, &obj->coords, &clip)) {
        return;
    }
    sgl_area_selfclip(&clip, &obj->area);

    /* optional floor / baseline band behind the bars */
    if (spectrum->floor_height > 0) {
        sgl_area_t floor = {
            .x1 = obj->coords.x1,
            .y1 = (int16_t)(obj->coords.y2 - spectrum->floor_height + 1),
            .x2 = obj->coords.x2,
            .y2 = obj->coords.y2,
        };
        sgl_draw_fill_rect(surf, &obj->area, &floor, 0,
                           spectrum->floor_color, SGL_ALPHA_MAX);
    }

    for (int i = 0; i < spectrum->bar_num; i++) {
        int16_t x = spectrum->bar_x[i];
        int16_t w = spectrum->bar_w[i];

        /* skip columns outside the dirty area */
        if (w <= 0 || x + w - 1 < clip.x1 || x > clip.x2) {
            continue;
        }
        sgl_spectrum_draw_peak(surf, spectrum, i, &clip);
        sgl_spectrum_draw_bar(surf, spectrum, i, &clip);
    }
}

/**
 * @brief create a spectrum object
 * @param parent parent of the spectrum
 * @return spectrum object
 */
sgl_obj_t* sgl_spectrum_create(sgl_obj_t* parent)
{
    sgl_spectrum_t *spectrum = sgl_malloc(sizeof(sgl_spectrum_t));
    if (spectrum == NULL) {
        SGL_LOG_ERROR("sgl_spectrum_create: malloc failed");
        return NULL;
    }

    /* set object all member to zero */
    memset(spectrum, 0, sizeof(sgl_spectrum_t));

    sgl_obj_t *obj = &spectrum->obj;
    sgl_obj_init(&spectrum->obj, parent);
    obj->construct_fn = sgl_spectrum_construct_cb;

    spectrum->alpha           = SGL_SPECTRUM_ALPHA;
    spectrum->bar_color       = SGL_SPECTRUM_BG_COLOR;
    spectrum->bar_color_low   = SGL_SPECTRUM_BG_COLOR;
    spectrum->bar_hat_color   = sgl_color_mixer(SGL_SPECTRUM_BG_COLOR, SGL_SPECTRUM_COLOR, 128);
    spectrum->floor_color     = SGL_SPECTRUM_BG_COLOR;
    spectrum->bar_mode        = SGL_SPECTRUM_MODE_BLOCK;
    spectrum->bar_gap         = 4;
    spectrum->bar_hat_height  = 3;
    spectrum->peak_fall       = SGL_SPECTRUM_HAT_FALL_DEFAULT;
    spectrum->gap_auto        = 1;
    spectrum->align_center    = 1;

    /* the shared fall animation owns the decay of bars and caps alike */
    sgl_spectrum_hat_anim_start(spectrum);

    return obj;
}

/**
 * @brief set spectrum bar number
 * @param obj spectrum object
 * @param number bar number
 * @return none
 * @note re-layouts the bars and resets the value/peak buffers; safe to call
 *       again with a different number.
 */
void sgl_spectrum_set_bar_number(sgl_obj_t *obj, uint16_t number)
{
    sgl_spectrum_t *spectrum = sgl_container_of(obj, sgl_spectrum_t, obj);

    /* clamp to the fixed buffer size */
    if (number > SGL_SPECTRUM_BAR_MAX) {
        number = SGL_SPECTRUM_BAR_MAX;
    }

    spectrum->bar_num = number;
    memset(spectrum->bar_value, 0, sizeof(spectrum->bar_value));
    memset(spectrum->bar_target, 0, sizeof(spectrum->bar_target));
    memset(spectrum->bar_peek, 0, sizeof(spectrum->bar_peek));
    memset(spectrum->bar_frac, 0, sizeof(spectrum->bar_frac));

    sgl_spectrum_layout(spectrum);
    sgl_spectrum_update_bar_colors(spectrum);
    sgl_obj_set_dirty(obj);
}

/**
 * @brief set spectrum bar value
 * @param obj spectrum object
 * @param index bar index
 * @param value bar value, 0..widget height in px (clamped)
 * @return none
 * @note the value becomes the easing target of the displayed bar. The
 *       widget's own looping animation moves the bar toward it at a fixed
 *       speed, so the motion is smooth no matter how often (or rarely) this
 *       is called, i.e. independent of the caller's update period. With the
 *       animation running it also owns the repaint (at most
 *       SGL_SPECTRUM_DIRTY_BAR_MAX horizontal bands); without it the band
 *       containing the bar is marked dirty.
 *       The peak cap is not touched here: it rides up attached to the bar
 *       inside the animation and only holds / falls slowly once the bar
 *       drops away from it. Treat a call as "raise toward value", not as
 *       "hold".
 */
void sgl_spectrum_set_bar_value(sgl_obj_t *obj, uint16_t index, uint16_t value)
{
    sgl_spectrum_t *spectrum = sgl_container_of(obj, sgl_spectrum_t, obj);
    int16_t display_old, target_new, top, peek_old;
    uint8_t cap_h;
    sgl_area_t area;

    if (index >= spectrum->bar_num) {
        return;
    }

    /* clamp: value is a pixel height, cannot exceed the widget inner height */
    if (value > spectrum->bar_height) {
        value = spectrum->bar_height;
    }

    display_old = (int16_t)spectrum->bar_value[index];
    target_new  = (int16_t)value;
    peek_old    = (int16_t)spectrum->bar_peek[index];

    if (spectrum->peak_fall == 0 || spectrum->hat_anim == NULL) {
        int16_t bands, b, first, last;

        /* no animation runs: apply the value immediately, as before */
        if (target_new == display_old && target_new <= peek_old) {
            return;
        }
        spectrum->bar_target[index] = value;
        spectrum->bar_frac[index]   = 0;
        spectrum->bar_value[index]  = value;
        if (target_new > peek_old) {
            spectrum->bar_peek[index] = value;
        }

        /* mark the horizontal band that contains this bar. The cap rides
         * `cap_h` px above its line, so the top margin must cover the highest
         * of the old bar, the new value and the old cap */
        cap_h   = spectrum->bar_hat_height ? spectrum->bar_hat_height : 3;
        top     = obj->coords.y2 - spectrum->bar_height;
        bands   = (spectrum->bar_num < SGL_SPECTRUM_DIRTY_BAR_MAX)
                ? (int16_t)spectrum->bar_num : (int16_t)SGL_SPECTRUM_DIRTY_BAR_MAX;
        b       = (int16_t)((int32_t)index * bands / spectrum->bar_num);
        first   = (int16_t)((int32_t)b * spectrum->bar_num / bands);
        last    = (int16_t)((int32_t)(b + 1) * spectrum->bar_num / bands) - 1;
        if (last >= (int16_t)spectrum->bar_num) {
            last = (int16_t)spectrum->bar_num - 1;
        }

        area.x1 = spectrum->bar_x[first];
        area.x2 = (int16_t)(spectrum->bar_x[last] + spectrum->bar_w[last] - 1);
        area.y1 = sgl_max(top, obj->coords.y2 - (sgl_max(sgl_max(display_old, target_new),
                                                         peek_old) + (int16_t)cap_h));
        area.y2 = obj->coords.y2;

        sgl_update_area(&area);
        return;
    }

    /* the animation owns the motion and marks the dirty bands itself, so only
     * the easing target has to be stored here */
    if (spectrum->bar_target[index] == value) {
        return;
    }
    spectrum->bar_target[index] = value;
}

/**
 * @brief set spectrum bar mode
 * @param obj spectrum object
 * @param mode bar mode
 * @return none
 * @note mode value:
 *       SGL_SPECTRUM_MODE_BAR: bar mode
 *       SGL_SPECTRUM_MODE_BLOCK: block mode
 *       SGL_SPECTRUM_MODE_BAR_HAT: bar mode with hat
 *       SGL_SPECTRUM_MODE_BLOCK_HAT: block mode with hat
 */
void sgl_spectrum_set_bar_mode(sgl_obj_t *obj, uint8_t mode)
{
    sgl_spectrum_t *spectrum = sgl_container_of(obj, sgl_spectrum_t, obj);

    spectrum->bar_mode = mode;
    spectrum->bar_gradient = !!(mode & SGL_SPECTRUM_MODE_GRADIENT);
    sgl_spectrum_update_bar_colors(spectrum);
    sgl_obj_set_dirty(obj);
}

/**
 * @brief set spectrum bar color
 * @param obj spectrum object
 * @param color bar color
 * @return none
 */
void sgl_spectrum_set_bar_color(sgl_obj_t *obj, sgl_color_t color)
{
    sgl_spectrum_t *spectrum = sgl_container_of(obj, sgl_spectrum_t, obj);
    spectrum->bar_color = color;
    sgl_spectrum_update_bar_colors(spectrum);
    sgl_obj_set_dirty(obj);
}

/**
 * @brief set the bottom (gradient) colour of the bars
 * @param obj spectrum object
 * @param color colour at the bottom of a full-height bar
 * @return none
 * @note setting this enables the gradient unless SGL_SPECTRUM_MODE_GRADIENT
 *       was explicitly cleared.
 */
void sgl_spectrum_set_bar_color_low(sgl_obj_t *obj, sgl_color_t color)
{
    sgl_spectrum_t *spectrum = sgl_container_of(obj, sgl_spectrum_t, obj);
    spectrum->bar_color_low = color;
    sgl_spectrum_update_bar_colors(spectrum);
    sgl_obj_set_dirty(obj);
}

/**
 * @brief set spectrum bar hat color
 * @param obj spectrum object
 * @param color bar hat color
 * @return none
 */
void sgl_spectrum_set_bar_hat_color(sgl_obj_t *obj, sgl_color_t color)
{
    sgl_spectrum_t *spectrum = sgl_container_of(obj, sgl_spectrum_t, obj);
    spectrum->bar_hat_color = color;
    sgl_obj_set_dirty(obj);
}

/**
 * @brief set spectrum bar hat height
 * @param obj spectrum object
 * @param height bar hat height
 * @return none
 */
void sgl_spectrum_set_bar_hat_height(sgl_obj_t *obj, uint8_t height)
{
    sgl_spectrum_t *spectrum = sgl_container_of(obj, sgl_spectrum_t, obj);
    spectrum->bar_hat_height = height;
    sgl_obj_set_dirty(obj);
}

/**
 * @brief set the corner radius of the bar tops
 * @param obj spectrum object
 * @param radius radius in px, clamped to half the bar width
 * @return none
 */
void sgl_spectrum_set_radius(sgl_obj_t *obj, uint8_t radius)
{
    sgl_spectrum_t *spectrum = sgl_container_of(obj, sgl_spectrum_t, obj);

    if (radius > SGL_SPECTRUM_ROUND_MAX) {
        radius = SGL_SPECTRUM_ROUND_MAX;
    }
    spectrum->round_radius = radius;
    sgl_spectrum_build_round_cut(radius, spectrum->cut);
    sgl_obj_set_dirty(obj);
}

/**
 * @brief enable or disable the vertical gradient
 * @param obj spectrum object
 * @param enable true to interpolate bar_color -> bar_color_low
 * @return none
 */
void sgl_spectrum_set_gradient(sgl_obj_t *obj, bool enable)
{
    sgl_spectrum_t *spectrum = sgl_container_of(obj, sgl_spectrum_t, obj);
    spectrum->bar_gradient = enable ? 1 : 0;
    sgl_obj_set_dirty(obj);
}

/**
 * @brief set the fall speed of the bars
 * @param obj spectrum object
 * @param fall_px pixels the bar target drops per SGL_SPECTRUM_HAT_ANIM_MS,
 *                0 freezes the bars and the caps
 * @return none
 * @note the fall is driven by the widget's built-in looping animation, so
 *       bars keep dropping even when no new bar value is set. The peak cap
 *       drops at a fraction of this speed (SGL_SPECTRUM_HAT_FALL_DIV), so
 *       it floats above the bars and stays visible longer.
 */
void sgl_spectrum_set_peak_fall(sgl_obj_t *obj, uint8_t fall_px)
{
    sgl_spectrum_t *spectrum = sgl_container_of(obj, sgl_spectrum_t, obj);
    spectrum->peak_fall = fall_px;
    spectrum->hat_fall_acc = 0;
    spectrum->hat_cap_acc = 0;
    sgl_obj_set_dirty(obj);
}

/**
 * @brief set a floor / baseline band under the bars
 * @param obj spectrum object
 * @param height band height in px, 0 disables it
 * @param color band color
 * @return none
 */
void sgl_spectrum_set_floor(sgl_obj_t *obj, uint8_t height, sgl_color_t color)
{
    sgl_spectrum_t *spectrum = sgl_container_of(obj, sgl_spectrum_t, obj);
    spectrum->floor_height = height;
    spectrum->floor_color = color;
    sgl_obj_set_dirty(obj);
}

/**
 * @brief force a gap between bars instead of the automatic one
 * @param obj spectrum object
 * @param gap gap in px, 0 restores automatic gap selection
 * @return none
 */
void sgl_spectrum_set_bar_gap(sgl_obj_t *obj, uint8_t gap)
{
    sgl_spectrum_t *spectrum = sgl_container_of(obj, sgl_spectrum_t, obj);
    spectrum->gap_auto = 1;                 /* kept for API compatibility */
    spectrum->bar_gap = gap ? gap : 4;
    sgl_spectrum_layout(spectrum);
    sgl_obj_set_dirty(obj);
}

/**
 * @brief set spectrum alpha
 * @param obj spectrum object
 * @param alpha alpha value
 * @return none
 */
void sgl_spectrum_set_alpha(sgl_obj_t *obj, uint8_t alpha)
{
    sgl_spectrum_t *spectrum = sgl_container_of(obj, sgl_spectrum_t, obj);
    spectrum->alpha = alpha;
    sgl_obj_set_dirty(obj);
}
