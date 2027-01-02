/* tests/widget_lifetime/lifetime.c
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
#include <stdlib.h>
#include <string.h>

static const char *selected;
static sgl_obj_t *pages[2];
static unsigned creates, destroys;

/**
 * @brief Create one configured widget on the temporary page.
 * @param root Inactive root, temporarily activated for the launcher API.
 * @return Widget owned by the page, or NULL on failure.
 */
static sgl_obj_t *build_widget(sgl_obj_t *root)
{
    static const uint8_t pixels[8] = {0};
    static const sgl_pixmap_t icon = {.width = 2, .height = 2, .bitmap.array = pixels};
    static const sgl_coverflow_card_t cards[] = {{.pixmap = &icon}, {.pixmap = &icon}};
    static const sgl_menu_item_t items[] = {SGL_MENU_ITEM("One", NULL)};
    static SGL_MENU_DEF(menu, "Menu", items);
    static const sgl_launcher_attr_t attr = {.icon_size = 16, .grid_row = 2, .grid_col = 2};
    static const int32_t data[] = {1, 2, 3};
    static char text[16] = "1234";
    sgl_obj_t *obj = NULL;

    if (!strcmp(selected, "launcher")) {
        sgl_obj_t *old = sgl_screen_act();
        sgl_screen_load(root);
        obj = sgl_launcher_create(&attr, &song23, NULL, 0, NULL);
        sgl_screen_load(old);
    }
    else if (!strcmp(selected, "coverflow")) {
        obj = sgl_coverflow_create(root, cards, 2);
    }
    else if (!strcmp(selected, "menu")) {
        obj = sgl_menu_create(root, &menu);
    }
    else if (!strcmp(selected, "filedialog")) {
        obj = sgl_filedialog_open_file(root, NULL);
    }
    else {
        static const struct {
            const char *name;
            sgl_obj_t *(*create)(sgl_obj_t *);
        } widgets[] = {
#define CREATE(name) {#name, sgl_##name##_create},
            // clang-format off
            CREATE(2dball)
            CREATE(analogclock)
            CREATE(arc)
            CREATE(arc_label)
            CREATE(avi)
            CREATE(bar)
            CREATE(barchart)
            CREATE(barcode)
            CREATE(battery)
            CREATE(box)
            CREATE(button)
            CREATE(calendar)
            CREATE(canvas)
            CREATE(charge)
            CREATE(checkbox)
            CREATE(circle)
            CREATE(curve)
            CREATE(digitalclock)
            CREATE(dropdown)
            CREATE(explorer)
            CREATE(filebrowser)
            CREATE(gauge)
            CREATE(gif)
            CREATE(gifdec)
            CREATE(icon)
            CREATE(img)
            CREATE(img_ext)
            CREATE(keyboard)
            CREATE(label)
            CREATE(label_ext)
            CREATE(led)
            CREATE(line)
            CREATE(linechart)
            CREATE(msgbox)
            CREATE(numberkbd)
            CREATE(piechart)
            CREATE(polygon)
            CREATE(progress)
            CREATE(qrcode)
            CREATE(rect)
            CREATE(rect_ext)
            CREATE(ring)
            CREATE(roller)
            CREATE(scale)
            CREATE(scope)
            CREATE(scrollview)
            CREATE(slider)
            CREATE(slimlabel)
            CREATE(span)
            CREATE(spectrum)
            CREATE(spinner)
            CREATE(sprite)
            CREATE(statusbar)
            CREATE(stepper)
            CREATE(switch)
            CREATE(table)
            CREATE(tabview)
            CREATE(textbox)
            CREATE(textedit)
            CREATE(textline)
            CREATE(textlist)
            CREATE(toast)
            CREATE(unzip_img)
            CREATE(viewlist)
            CREATE(win)
            CREATE(winslate)

// clang-format on
#undef CREATE
        };
        for (size_t i = 0; i < sizeof(widgets) / sizeof(widgets[0]); ++i) {
            if (!strcmp(selected, widgets[i].name)) {
                obj = widgets[i].create(root);
                break;
            }
        }
    }
    if (!obj) {
        return NULL;
    }
    sgl_obj_set_size(obj, 144, 96);
    if (!strcmp(selected, "linechart")) {
        sgl_linechart_set_series_count(obj, 1);
        sgl_linechart_set_series_count(obj, 2);
        sgl_linechart_set_series_y_array(obj, 0, data, 3);
    }
    if (!strcmp(selected, "barchart")) {
        sgl_barchart_set_series_count(obj, 1);
        sgl_barchart_set_series_count(obj, 2);
        sgl_barchart_set_series_y_array(obj, 0, data, 3);
    }
    if (!strcmp(selected, "piechart")) {
        sgl_piechart_set_slice_count(obj, 1);
        sgl_piechart_set_slice_count(obj, 2);
        sgl_piechart_set_slice_value(obj, 0, 42);
    }
    if (!strcmp(selected, "dropdown")) {
        sgl_dropdown_set_option_dynamic(obj, "A\nB");
        sgl_dropdown_add_option(obj, "C");
    }
    if (!strcmp(selected, "qrcode")) {
        sgl_qrcode_set_version(obj, 2);
        sgl_qrcode_set_text(obj, "test");
    }
    if (!strcmp(selected, "menu")) {
        sgl_menu_set_font(obj, &song23);
    }
    if (!strcmp(selected, "viewlist")) {
        sgl_viewlist_set_item_num(obj, 3);
    }
    if (!strcmp(selected, "charge")) {
        sgl_charge_set_animated(obj, true);
    }
    if (!strcmp(selected, "digitalclock")) {
        sgl_digitalclock_set_flip_time(obj, 500);
        sgl_digitalclock_set_time(obj, 12, 30, 15);
        sgl_digitalclock_set_time(obj, 12, 30, 16);
    }
    if (!strcmp(selected, "roller")) {
        sgl_roller_set_option_dynamic(obj, "A\nB");
        sgl_roller_set_option_dynamic(obj, "A\nB\nC");
    }
    if (!strcmp(selected, "textlist")) {
        sgl_textlist_add_item(obj, "One");
    }
    if (!strcmp(selected, "tabview")) {
        sgl_tabview_add_tab(obj, "Tab");
    }
    if (!strcmp(selected, "spinner")) {
        sgl_spinner_start(obj);
    }
    if (!strcmp(selected, "textedit")) {
        sgl_textedit_cursor_blink_start(obj);
    }
    if (!strcmp(selected, "toast")) {
        sgl_toast_set_text(obj, "Hi");
        sgl_toast_show(obj);
    }
    if (!strcmp(selected, "spectrum")) {
        sgl_spectrum_set_bar_number(obj, 4);
    }
    if (!strcmp(selected, "switch")) {
        sgl_event_send_obj(obj, SGL_EVENT_PRESSED);
        sgl_event_task();
    }
    if (!strcmp(selected, "arc_label")) {
        sgl_arc_label_set_font(obj, &song23);
        sgl_arc_label_set_text_fmt_dynamic(obj, "%d", 1234);
        sgl_arc_label_set_text_buffer(obj, text, sizeof(text));
    }
    if (!strcmp(selected, "label_ext")) {
        sgl_label_ext_set_font(obj, &song23);
        sgl_label_ext_set_text_fmt_dynamic(obj, "%d", 1234);
        sgl_label_ext_set_text_buffer(obj, text, sizeof(text));
    }
    if (!strcmp(selected, "label")) {
        sgl_label_set_font(obj, &song23);
        sgl_label_set_text_fmt_dynamic(obj, "%d", 1234);
        sgl_label_set_text_buffer(obj, text, sizeof(text));
    }

    return obj;
}

/**
 * @brief Manage the resident home and one temporary widget page.
 * @param ctx Unused.
 * @param id Zero for home, one for the test page.
 * @param event Lifecycle operation.
 * @param ms Elapsed time, unused.
 * @return False on creation failure.
 */
static bool on_page(void *ctx, uint8_t id, sgl_page_manager_event_t event, uint32_t ms)
{
    (void)ctx;
    (void)ms;
    if (event == SGL_PM_CREATE) {
        pages[id] = sgl_obj_create(NULL);
        if (!pages[id]) {
            return false;
        }
        if (id) {
            sgl_obj_t *widget = build_widget(pages[id]);
            if (!widget || widget->parent != pages[id]) {
                sgl_obj_delete(pages[id]);
                pages[id] = NULL;
                return false;
            }
            ++creates;
        }
    }
    else if (event == SGL_PM_LOAD) {
        sgl_screen_load(pages[id]);
    }
    else if (event == SGL_PM_DESTROY) {
        if (!pages[id] || pages[id] == sgl_screen_act()) {
            abort();
        }
        sgl_obj_delete(pages[id]);
        pages[id] = NULL;
        if (id) {
            ++destroys;
        }
    }
    return true;
}

/**
 * @brief Acknowledge a headless display update.
 * @param area Display region.
 * @param pixels Display buffer.
 * @return None.
 */
static void flush(sgl_area_t *area, sgl_color_t *pixels)
{
    (void)area;
    (void)pixels;
    sgl_fbdev_flush_ready();
}

static unsigned clicks;

/**
 * @brief Count deliveries to surviving buttons.
 * @param event Button event.
 * @return None.
 */
static void count_clicks(sgl_event_t *event)
{
    if (event->type == SGL_EVENT_CLICKED) {
        ++clicks;
    }
}

/**
 * @brief Check queued events, key slots and animations across subtree removal.
 * @param cycles Number of repetitions.
 * @return Zero if only the surviving button receives clicks and the heap recovers.
 */
static int test_references(unsigned cycles)
{
    sgl_obj_t *live = sgl_button_create(sgl_screen_act());
    if (!live) {
        return 8;
    }
    sgl_obj_set_event_cb(live, count_clicks, NULL);
    size_t initial = sgl_mm_get_monitor().free_size;
    for (unsigned i = 0; i < cycles; ++i) {
        sgl_obj_t *root = sgl_obj_create(NULL);
        sgl_key_group_t *group = sgl_key_group_create(1);
        if (!root || !group) {
            return 8;
        }
        sgl_obj_t *child = sgl_button_create(root);
        if (!child || sgl_key_group_add_obj(group, child) < 0) {
            return 8;
        }
        sgl_obj_set_event_cb(child, count_clicks, NULL);
        sgl_event_send_obj(child, SGL_EVENT_CLICKED);
        sgl_event_send_obj(live, SGL_EVENT_CLICKED);
        sgl_anim_t local;
        sgl_anim_init(&local);
        sgl_anim_set_data(&local, child);
        sgl_anim_set_act_duration(&local, 200);
        sgl_anim_start(&local, 1);
        sgl_anim_move_obj_hori(child, 10, 200, SGL_ANIM_PATH_LINEAR);
        sgl_anim_move_obj_hori(child, 20, 300, SGL_ANIM_PATH_LINEAR);
        sgl_obj_delete(root);
        if (group->obj[0] || !local.finished || local.data) {
            return 9;
        }
        sgl_key_group_delete(group);
        sgl_key_right();
        sgl_event_task();
        sgl_tick_inc(20);
        sgl_anim_task();
        if (clicks != i + 1 || initial != sgl_mm_get_monitor().free_size) {
            return 10;
        }
    }
    return 0;
}

/**
 * @brief Run each widget in a fresh SGL process, sampling the same state on every return.
 * @param argc Number of arguments.
 * @param argv Widget name and optional cycle count.
 * @return Zero only when every cycle releases all page allocations.
 */
int main(int argc, char **argv)
{
    static sgl_color_t lines[320 * 4];
    sgl_fbinfo_t lcd = {
        .xres = 320, .yres = 240, .flush_area = flush, .buffer = {lines, NULL}, .buffer_size = 320 * 4};
    static const uint8_t flags[] = {SGL_PM_KEEP, 0};
    static const sgl_page_manager_config_t cfg = {.handler = on_page, .flags = flags, .count = 2, .history = 1};
    sgl_page_manager_t m = {0};
    uint8_t storage[SGL_PM_STORAGE(2, 1)];
    unsigned cycles = argc == 3 ? (unsigned)atoi(argv[2]) : 10000;
    if (argc < 2 || !cycles) {
        return 2;
    }
    selected = argv[1];
    if (sgl_fbdev_register(&lcd) || sgl_init()) {
        return 3;
    }
    sgl_set_system_font(&song23);
    if (!strcmp(argv[1], "references")) {
        return test_references(cycles);
    }

    sgl_obj_t *fallback = sgl_screen_act();
    if (sgl_page_manager_init(&m, &cfg, NULL, storage, sizeof(storage))) {
        return 4;
    }
    size_t initial = sgl_mm_get_monitor().free_size;
    size_t loaded = 0, first = 0, last = 0;
    unsigned drift = 0;
    for (unsigned i = 0; i < cycles; ++i) {
        if (sgl_page_manager_push(&m, 1) || sgl_screen_act() != pages[1]) {
            return 5;
        }
        if (!strcmp(selected, "menu") || !strcmp(selected, "viewlist")) {
            /* Render the first frame and leave before any animation advances. */
            sgl_task_handler_sync();
        }
        if (!i) {
            loaded = sgl_mm_get_monitor().free_size;
        }
        if (sgl_page_manager_back(&m) || sgl_screen_act() != pages[0] || sgl_page_manager_tick(&m, 0) ||
            pages[1] || m.loaded != 1) {
            return 6;
        }
        last = sgl_mm_get_monitor().free_size;
        if (!i) {
            first = last;
        }
        if (last != initial) {
            ++drift;
        }
    }
    sgl_screen_load(fallback);
    if (sgl_page_manager_close(&m)) {
        return 7;
    }
    printf("%s,%u,%u,%zu,%zu,%zu,%zu,%u\n", selected, creates, destroys, initial, initial - loaded,
           initial - first, initial - last, drift);
    return (drift || creates != cycles || destroys != cycles) ? 1 : 0;
}
