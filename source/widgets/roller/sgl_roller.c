/* source/widgets/sgl_roller.c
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

#include <string.h>
#include "sgl_roller.h"

/** Item height = font height + 6 (per spec) */
static inline int roller_item_height(const sgl_roller_t *roller)
{
    return sgl_font_get_height(roller->font) + 6;
}

/** Effective draw height: max(widget height, 3 * item_h) */
static inline int roller_draw_height(const sgl_roller_t *roller, int item_h)
{
    int widget_h = sgl_obj_get_height((sgl_obj_t *)&roller->obj);
    return sgl_max(widget_h, 3 * item_h);
}

static int roller_wrap_index(int idx, int item_num)
{
    if (item_num <= 0) return 0;
    idx %= item_num;
    if (idx < 0) idx += item_num;
    return idx;
}

static int roller_text_offset_for_index(const sgl_roller_t *roller, int idx)
{
    if (!roller->opt_text || roller->item_num == 0) return 0;
    return sgl_separated_option_get_offset(roller->opt_text, (uint16_t)roller_wrap_index(idx, roller->item_num));
}

/** Free dynamic text buffer if owned */
static void roller_free_dynamic_text(sgl_roller_t *roller)
{
    if (roller->dynamic_text && roller->opt_text) {
        sgl_free(roller->opt_text);
        roller->opt_text = NULL;
        roller->dynamic_text = 0;
    }
}

/** Recalculate item_num and text_offset from opt_text */
static void roller_update_item_count(sgl_roller_t *roller)
{
    roller->item_num = sgl_separated_option_get_count(roller->opt_text);
    if (roller->item_selected >= 0 && roller->opt_text) {
        roller->text_offset = (uint16_t)sgl_separated_option_get_offset(roller->opt_text, roller->item_selected);
    }
}

/* Unbounded virtual range for infinite mode (far above any real offset,
 * keeps the sgl_scroll soft-limit arithmetic overflow-free) */
#define ROLLER_INFINITE_RANGE   0x3FFFFFFF

/** Scroll upper limit seen by the shared sgl_scroll physics */
static int32_t roller_range(const sgl_roller_t *roller, int item_h)
{
    if (roller->infinite || roller->item_num == 0)
        return ROLLER_INFINITE_RANGE;
    return (int32_t)(roller->item_num - 1) * item_h;
}

/** Derive the selection from sc.offset; with snap != 0 also quantize the
 *  offset onto the item grid (infinite mode wraps around the option period) */
static void roller_sync_selection(sgl_roller_t *roller, int item_h, uint8_t snap)
{
    int32_t period = (int32_t)roller->item_num * item_h;
    int32_t offset = roller->sc.offset;
    int idx;

    if (roller->infinite) {
        offset %= period;
        if (offset < 0)
            offset += period;
        idx = roller_wrap_index((int)((offset + item_h / 2) / item_h), roller->item_num);
    } else {
        if (offset < 0)
            offset = 0;
        if (offset > period - item_h)
            offset = period - item_h;
        idx = (int)((offset + item_h / 2) / item_h);
    }

    if (snap)
        roller->sc.offset = (int32_t)idx * item_h;
    roller->item_selected = (int16_t)idx;
    roller->text_offset = (uint16_t)roller_text_offset_for_index(roller, idx);
}

/** Physics commit: live-follow the nearest item while coasting, quantize
 *  onto the grid once the settle frame is reached (coasting just cleared) */
static void sgl_roller_scroll_commit(sgl_scroll_t *sc)
{
    sgl_roller_t *roller = sgl_container_of(sc, sgl_roller_t, sc);

    if (roller->item_num == 0)
        return;

    roller_sync_selection(roller, roller_item_height(roller), (uint8_t)(sc->coasting == 0U));
    sgl_obj_set_dirty(&roller->obj);
}

static void sgl_roller_construct_cb(sgl_surf_t *surf, sgl_obj_t *obj, sgl_event_t *evt)
{
    sgl_roller_t *roller = sgl_container_of(obj, sgl_roller_t, obj);
    const int item_h = roller_item_height(roller);
    int16_t obj_w = sgl_obj_get_width(obj);

    switch (evt->type) {
    case SGL_EVENT_DRAW_MAIN: {
        char text_buf[128];

        /* Draw background */
        sgl_draw_rect_t bg_desc = {
            .alpha = roller->alpha,
            .color = roller->bg_color,
            .border = obj->border,
            .border_alpha = roller->alpha,
            .border_color = roller->border_color,
            .border_mask = obj->focus,
            .radius = obj->radius,
            .pixmap = NULL,
        };
        sgl_draw_rect(surf, &obj->area, &obj->coords, &bg_desc);

        if (!roller->opt_text || roller->item_num == 0) break;

        /* Compute draw area: use widget height, at least 3 rows */
        const int draw_h = roller_draw_height(roller, item_h);
        const int widget_h = sgl_obj_get_height(obj);
        const int draw_y1 = obj->coords.y1;
        const int draw_y2 = draw_y1 + draw_h - 1;

        /* Selected band: vertically centered in widget area (not draw area) */
        const int band_y1 = draw_y1 + (widget_h - item_h) / 2;
        const int band_y2 = band_y1 + item_h - 1;
        sgl_area_t band_area = {
            .x1 = obj->area.x1 + obj->border, .x2 = obj->area.x2 - obj->border,
            .y1 = sgl_max((int16_t)band_y1, obj->coords.y1),
            .y2 = sgl_min((int16_t)band_y2, obj->coords.y2),
        };
        sgl_draw_fill_rect(surf, &obj->area, &band_area, 0, roller->selected_color, roller->alpha);

        /* Text vertical centering within item */
        const int font_h = sgl_font_get_height(roller->font);
        const int text_y_off = (item_h - font_h) / 2;
        int16_t align_x;

        /* Items start so that item 0 aligns with band when offset == 0 */
        if (roller->infinite) {
            int idx_base = 0;
            int32_t period = (int32_t)roller->item_num * item_h;
            int32_t view_offset = roller->sc.offset % period;
            int16_t item_draw_y;

            if (view_offset < 0)
                view_offset += period;
            item_draw_y = (int16_t)(band_y1 - view_offset);

            if (item_draw_y > draw_y1) {
                int delta = (item_draw_y - draw_y1 + item_h - 1) / item_h;
                idx_base -= delta;
                item_draw_y -= (int16_t)(delta * item_h);
            } else if (item_draw_y + item_h < draw_y1) {
                int delta = (draw_y1 - (item_draw_y + item_h) + item_h - 1) / item_h + 1;
                idx_base += delta;
                item_draw_y += (int16_t)(delta * item_h);
            }

            while (item_draw_y <= draw_y2) {
                int offset = roller_text_offset_for_index(roller, idx_base);
                int len = sgl_separated_option_get_text_len(roller->opt_text, offset);
                int copy_len = len < (int)sizeof(text_buf) - 1 ? len : (int)sizeof(text_buf) - 1;
                memcpy(text_buf, roller->opt_text + offset, copy_len);
                text_buf[copy_len] = '\0';

                /* horizontally centered inside the widget */
                align_x = obj->coords.x1 + (obj_w - (int16_t)sgl_font_get_string_width(text_buf, roller->font)) / 2;
                sgl_draw_string(surf, &obj->area, align_x,
                                item_draw_y + text_y_off, text_buf,
                                roller->text_color, roller->alpha, roller->font);

                idx_base++;
                item_draw_y += item_h;
            }
        } else {
            int offset = 0;
            int16_t item_draw_y = (int16_t)(band_y1 - roller->sc.offset);

            while (roller->opt_text[offset] != '\0' && item_draw_y + item_h < draw_y1) {
                int len = sgl_separated_option_get_text_len(roller->opt_text, offset);
                offset += len;
                if (roller->opt_text[offset] == '\n') offset++;
                item_draw_y += item_h;
            }

            while (roller->opt_text[offset] != '\0' && item_draw_y <= draw_y2) {
                int len = sgl_separated_option_get_text_len(roller->opt_text, offset);
                int copy_len = len < (int)sizeof(text_buf) - 1 ? len : (int)sizeof(text_buf) - 1;
                memcpy(text_buf, roller->opt_text + offset, copy_len);
                text_buf[copy_len] = '\0';

                /* horizontally centered inside the widget */
                align_x = obj->coords.x1 + (obj_w - (int16_t)sgl_font_get_string_width(text_buf, roller->font)) / 2;
                sgl_draw_string(surf, &obj->area, align_x, item_draw_y + text_y_off, text_buf,
                                roller->text_color, roller->alpha, roller->font);

                offset += len;
                if (roller->opt_text[offset] == '\n') offset++;
                item_draw_y += item_h;
            }
        }
    } break;

    case SGL_EVENT_PRESSED:
        sgl_scroll_press(&roller->sc, evt->pos.y);
        sgl_obj_set_dirty(obj);
        break;

    case SGL_EVENT_MOVE_UP:
    case SGL_EVENT_MOVE_DOWN:
    case SGL_EVENT_MOVE_LEFT:
    case SGL_EVENT_MOVE_RIGHT: {
        int32_t old_offset = roller->sc.offset;

        /* frame events are classified by the dominant axis; a slightly
         * diagonal drag therefore produces LEFT/RIGHT frames whose vertical
         * delta would otherwise be delayed until the next UP/DOWN frame and
         * show up as a freeze-then-jump. Run the scroll physics on every
         * motion frame and only use the Y coordinate. */
        if (sgl_scroll_stay(&roller->sc, evt->pos.y, roller_range(roller, item_h))) {
            if (roller->infinite && roller->item_num > 0) {
                /* keep the offset inside one period so endless rotation never runs into the soft limits */
                int32_t period = (int32_t)roller->item_num * item_h;
                roller->sc.offset %= period;
                if (roller->sc.offset < 0)
                    roller->sc.offset += period;
            }
            if (roller->sc.offset != old_offset) {
                sgl_obj_set_dirty(obj);
            }
        }
    } break;

    case SGL_EVENT_RELEASED: {
        if (roller->item_num == 0)
            break;

        if (roller->infinite) {
            int32_t period = (int32_t)roller->item_num * item_h;
            roller->sc.offset %= period;
            if (roller->sc.offset < 0)
                roller->sc.offset += period;
        }

        const int32_t range = roller_range(roller, item_h);
        roller->sc.range = range;
        roller->sc.commit = sgl_roller_scroll_commit;
        if (sgl_scroll_release(&roller->sc, range)) {
            sgl_scroll_anim_start(&roller->sc);
        } else {
            /* no inertia needed: align onto the nearest item right away */
            roller_sync_selection(roller, item_h, 1U);
        }
        sgl_obj_set_dirty(obj);
    } break;

    case SGL_EVENT_DESTROYED:
        sgl_scroll_anim_stop(&roller->sc);
        roller_free_dynamic_text(roller);
        break;

    case SGL_EVENT_KEY_UP:
    case SGL_EVENT_KEY_LEFT:
    case SGL_EVENT_KEY_DOWN:
    case SGL_EVENT_KEY_RIGHT:
        if (roller->item_num == 0) break;
        if (evt->type == SGL_EVENT_KEY_UP || evt->type == SGL_EVENT_KEY_LEFT) {
            if (roller->infinite) {
                roller->item_selected = (int16_t)roller_wrap_index(roller->item_selected - 1, roller->item_num);
            } else if (roller->item_selected > 0) {
                roller->item_selected--;
            }
        }
        else {
            if (roller->infinite) {
                roller->item_selected = (int16_t)roller_wrap_index(roller->item_selected + 1, roller->item_num);
            } else if (roller->item_selected < (int)roller->item_num - 1) {
                roller->item_selected++;
            }
        }

        if (roller->item_selected >= 0 && roller->item_selected < (int)roller->item_num) {
            sgl_scroll_anim_stop(&roller->sc);
            roller->text_offset = (uint16_t)roller_text_offset_for_index(roller, roller->item_selected);
            roller->sc.offset = (int32_t)roller->item_selected * item_h;
        }
        sgl_obj_set_dirty(obj);
        break;

    default:
        break;
    }
}

/**
 * @brief create a roller object
 * @param parent parent of the roller
 * @return roller object
 */
sgl_obj_t* sgl_roller_create(sgl_obj_t* parent)
{
    sgl_roller_t *roller = sgl_malloc(sizeof(sgl_roller_t));
    if (roller == NULL) {
        SGL_LOG_ERROR("sgl_roller_create: malloc failed");
        return NULL;
    }

    memset(roller, 0, sizeof(sgl_roller_t));
    sgl_obj_t *obj = &roller->obj;
    sgl_obj_init(&roller->obj, parent);
    obj->construct_fn = sgl_roller_construct_cb;
    sgl_obj_set_clickable(obj);
    sgl_obj_set_editable(obj);
    sgl_obj_set_movable(obj);
    sgl_obj_set_border_width(obj, 1);

    roller->bg_color = SGL_ROLLER_COLOR;
    roller->border_color = SGL_ROLLER_BORDER_COLOR;
    roller->text_color = SGL_ROLLER_TEXT_COLOR;
    roller->selected_color = sgl_color_mixer(SGL_ROLLER_COLOR, SGL_ROLLER_BG_COLOR, 128);
    roller->font = sgl_get_system_font();
    roller->alpha = SGL_ROLLER_ALPHA;
    roller->item_selected = -1;
    roller->opt_text = NULL;
    roller->dynamic_text = 0;
    roller->infinite = 0;
    sgl_scroll_reset(&roller->sc);

    return obj;
}

/**
 * @brief set roller options with static text (no copy)
 * @param obj roller object
 * @param text static text
 * @return none
 */
void sgl_roller_set_option_static(sgl_obj_t *obj, const char *text)
{
    sgl_roller_t *roller = sgl_container_of(obj, sgl_roller_t, obj);

    roller_free_dynamic_text(roller);
    roller->opt_text = (char *)text;
    roller->dynamic_text = 0;
    roller->item_selected = 0;
    roller_update_item_count(roller);
    sgl_scroll_anim_stop(&roller->sc);
    roller->sc.offset = 0;
    sgl_obj_set_dirty(obj);
}

/**
 * @brief set roller options with dynamic text (makes a copy)
 * @param obj roller object
 * @param text dynamic text
 * @return none
 */
void sgl_roller_set_option_dynamic(sgl_obj_t *obj, const char *text)
{
    sgl_roller_t *roller = sgl_container_of(obj, sgl_roller_t, obj);

    /* Preserve the current options and selection if the new text does not fit. */
    size_t len = strlen(text) + 1;
    if (roller->dynamic_text && len <= strlen(roller->opt_text) + 1) {
        memmove(roller->opt_text, text, len);
    }
    else {
        char *buf = roller->dynamic_text ? sgl_realloc(roller->opt_text, len) : sgl_malloc(len);
        if (!buf) {
            SGL_LOG_ERROR("sgl_roller_set_option_dynamic: allocation failed");
            return;
        }
        memcpy(buf, text, len);
        roller->opt_text = buf;
        roller->dynamic_text = 1;
    }
    roller->item_selected = 0;
    roller_update_item_count(roller);
    sgl_scroll_anim_stop(&roller->sc);
    roller->sc.offset = 0;
    sgl_obj_set_dirty(obj);
}

/**
 * @brief get selected item index
 * @param obj roller object
 * @return selected item index
 */
int sgl_roller_get_selected_index(sgl_obj_t *obj)
{
    sgl_roller_t *roller = sgl_container_of(obj, sgl_roller_t, obj);
    return roller->item_selected;
}

/**
 * @brief set infinite mode
 * @param obj roller object
 * @param enable true to enable infinite mode, false to disable
 * @return none
 */
void sgl_roller_set_infinite_mode(sgl_obj_t *obj, bool enable)
{
    sgl_roller_t *roller = sgl_container_of(obj, sgl_roller_t, obj);
    uint32_t new_infinite = enable ? 1U : 0U;
    if (roller->infinite == new_infinite) return;
    roller->infinite = new_infinite;

    /* re-anchor the offset on the current selection in the new mode */
    sgl_scroll_anim_stop(&roller->sc);
    if (roller->item_num > 0 && roller->item_selected >= 0) {
        if (!roller->infinite && roller->item_selected >= (int)roller->item_num)
            roller->item_selected = (int16_t)(roller->item_num - 1);
        roller->text_offset = (uint16_t)roller_text_offset_for_index(roller, roller->item_selected);
        roller->sc.offset = (int32_t)roller->item_selected * roller_item_height(roller);
    }

    sgl_obj_set_dirty(obj);
}

/**
 * @brief get selected item text
 * @param obj roller object
 * @param buf buffer to store text
 * @param buf_size size of buffer
 * @return true if text was copied, false otherwise
 */

bool sgl_roller_get_selected_text(sgl_obj_t *obj, char *buf, int buf_size)
{
    sgl_roller_t *roller = sgl_container_of(obj, sgl_roller_t, obj);
    if (!roller->opt_text || roller->item_selected < 0 || roller->item_selected >= roller->item_num) {
        return false;
    }
    int len = sgl_separated_option_get_text_len(roller->opt_text, roller->text_offset);
    if (len >= buf_size) len = buf_size - 1;
    memcpy(buf, roller->opt_text + roller->text_offset, len);
    buf[len] = '\0';
    return true;
}

/**
 * @brief set roller text color
 * @param obj roller object
 * @param color text color
 * @return none
 */
void sgl_roller_set_text_color(sgl_obj_t *obj, sgl_color_t color)
{
    sgl_roller_t *roller = sgl_container_of(obj, sgl_roller_t, obj);
    if (roller->text_color.full == color.full) return;
    roller->text_color = color;
    sgl_obj_set_dirty(obj);
}

/**
 * @brief set roller selected item color
 * @param obj roller object
 * @param color selected item color
 * @return none
 */
void sgl_roller_set_selected_color(sgl_obj_t *obj, sgl_color_t color)
{
    sgl_roller_t *roller = sgl_container_of(obj, sgl_roller_t, obj);
    if (roller->selected_color.full == color.full) return;
    roller->selected_color = color;
    sgl_obj_set_dirty(obj);
}

/**
 * @brief set roller background color
 * @param obj roller object
 * @param color background color
 * @return none
 */
void sgl_roller_set_bg_color(sgl_obj_t *obj, sgl_color_t color)
{
    sgl_roller_t *roller = sgl_container_of(obj, sgl_roller_t, obj);
    if (roller->bg_color.full == color.full) return;
    roller->bg_color = color;
    sgl_obj_set_dirty(obj);
}

/**
 * @brief set roller border color
 * @param obj roller object
 * @param color border color
 * @return none
 */
void sgl_roller_set_border_color(sgl_obj_t *obj, sgl_color_t color)
{
    sgl_roller_t *roller = sgl_container_of(obj, sgl_roller_t, obj);
    if (roller->border_color.full == color.full) return;
    roller->border_color = color;
    sgl_obj_set_dirty(obj);
}

/**
 * @brief set roller text font
 * @param obj roller object
 * @param font text font
 * @return none
 */
void sgl_roller_set_text_font(sgl_obj_t *obj, const sgl_font_t *font)
{
    sgl_roller_t *roller = sgl_container_of(obj, sgl_roller_t, obj);
    if (roller->font == font) return;
    roller->font = font;
    sgl_scroll_anim_stop(&roller->sc);
    roller->sc.offset = (roller->item_selected > 0) ? (int32_t)roller->item_selected * roller_item_height(roller) : 0;
    sgl_obj_set_dirty(obj);
}

/**
 * @brief set roller alpha
 * @param obj roller object
 * @param alpha alpha value
 * @return none
 */
void sgl_roller_set_alpha(sgl_obj_t *obj, uint8_t alpha)
{
    sgl_roller_t *roller = sgl_container_of(obj, sgl_roller_t, obj);
    if (roller->alpha == alpha) return;
    roller->alpha = alpha;
    sgl_obj_set_dirty(obj);
}

/**
 * @brief set roller border radius
 * @param obj roller object
 * @param radius border radius
 * @return none
 */
void sgl_roller_set_radius(sgl_obj_t *obj, int16_t radius)
{
    sgl_obj_set_radius(obj, radius);
    sgl_obj_set_dirty(obj);
}

/**
 * @brief set roller border width
 * @param obj roller object
 * @param width border width
 * @return none
 */
void sgl_roller_set_border_width(sgl_obj_t *obj, uint8_t width)
{
    sgl_obj_set_border_width(obj, width);
}
