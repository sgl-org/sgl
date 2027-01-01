/* examples/page_manager/page_manager.c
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

#if CONFIG_SGL_PAGE_MANAGER

enum { HOME_ID, SETUP_ID, REVIEW_ID, PAGE_COUNT };

static sgl_page_manager_t manager;
static sgl_obj_t *pages[PAGE_COUNT];
static uint8_t storage[SGL_PM_STORAGE(PAGE_COUNT, 4)];

/**
 * @brief Navigate on release. The old button must survive event dispatch.
 * @param e Button event. A non-null data pointer identifies the Home button.
 * @return None.
 */
static void navigate(sgl_event_t *e)
{
    if (e->type != SGL_EVENT_CLICKED) {
        return;
    }
    if (sgl_event_get_data(e)) {
        sgl_page_manager_home(&manager);
    }
    else if (manager.current == REVIEW_ID) {
        sgl_page_manager_back(&manager);
    }
    else {
        sgl_page_manager_push(&manager, manager.current + 1);
    }
}

/**
 * @brief Create a navigation button on an inactive page.
 * @param root Parent page.
 * @param text Static caption.
 * @param home Select the secondary action.
 * @return False on allocation failure.
 */
static bool add_button(sgl_obj_t *root, const char *text, bool home)
{
    sgl_obj_t *button = sgl_button_create(root);
    if (!button) {
        return false;
    }
    sgl_obj_set_size(button, 140, 44);
    sgl_obj_set_pos(button, 16, home ? 76 : 16);
    sgl_button_set_text(button, text);
    sgl_obj_set_event_cb(button, navigate, home ? root : NULL);
    return true;
}

/**
 * @brief Own the screen objects and connect the manager to SGL.
 * @param ctx Unused.
 * @param id Index in the page table.
 * @param event Lifecycle event.
 * @param ms Elapsed time, unused in this example.
 * @return False if the page could not be built.
 */
static bool page_event(void *ctx, uint8_t id, sgl_page_manager_event_t event, uint32_t ms)
{
    static const char *const next[] = {"Setup", "Review", "Back"};
    (void)ctx;
    (void)ms;

    if (event == SGL_PM_CREATE) {
        sgl_obj_t *root = sgl_obj_create(NULL);
        if (!root) {
            return false;
        }
        if (!add_button(root, next[id], false) || (id != HOME_ID && !add_button(root, "Home", true))) {
            sgl_obj_delete(root);
            return false;
        }
        pages[id] = root;
    }
    else if (event == SGL_PM_LOAD) {
        sgl_screen_load(pages[id]);
    }
    else if (event == SGL_PM_DESTROY) {
        sgl_obj_delete(pages[id]);
        pages[id] = NULL;
    }
    return true;
}

/**
 * @brief Start the example after SGL initialization.
 * @return None.
 * @note Call sgl_page_manager_example_poll() after each sgl_task_handler().
 */
void sgl_page_manager_example(void)
{
    static const uint8_t flags[PAGE_COUNT] = {SGL_PM_KEEP, 0, 0};
    static const sgl_page_manager_config_t config = {.handler = page_event,
                                                     .flags = flags,
                                                     .count = PAGE_COUNT,
                                                     .startup = HOME_ID,
                                                     .history = 4,
                                                     .cache = 1};

    if (sgl_page_manager_init(&manager, &config, NULL, storage, sizeof(storage)) != SGL_PM_OK) {
        SGL_LOG_ERROR("Page manager initialization failed");
    }
}

/**
 * @brief Collect excess cached pages after input dispatch.
 * @return None.
 */
void sgl_page_manager_example_poll(void) { sgl_page_manager_tick(&manager, 0); }

#endif
