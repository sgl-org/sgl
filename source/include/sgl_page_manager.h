/* source/include/sgl_page_manager.h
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

#ifndef SGL_PAGE_MANAGER_H
#define SGL_PAGE_MANAGER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SGL_PM_NONE UINT8_MAX
#define SGL_PM_KEEP 1u       /* Create at startup and keep until close. */
#define SGL_PM_BACKGROUND 2u /* Receive ticks while loaded but inactive. */
#define SGL_PM_STORAGE(count, history) ((count) + (history))

typedef enum {
    SGL_PM_CREATE,
    SGL_PM_LEAVE,
    SGL_PM_LOAD,
    SGL_PM_ENTER,
    SGL_PM_TICK,
    SGL_PM_DESTROY
} sgl_page_manager_event_t;

typedef enum { SGL_PM_OK, SGL_PM_INVALID, SGL_PM_BUSY, SGL_PM_CREATE_FAILED } sgl_page_manager_result_t;

/**
 * @brief Handle a page transition on the GUI thread. Nested navigation returns SGL_PM_BUSY.
 * @param ctx Caller context.
 * @param id Page index in [0, count).
 * @param event CREATE builds an inactive page. LOAD must activate it synchronously.
 *              DESTROY releases the entire page and any external references.
 * @param ms Elapsed milliseconds for TICK, zero otherwise.
 * @return On CREATE, clean up partial allocations and return false on failure.
 *         Other events cannot fail and their return values are ignored.
 */
typedef bool (*sgl_page_manager_handler_t)(void *ctx, uint8_t id, sgl_page_manager_event_t event, uint32_t ms);

typedef struct {
    sgl_page_manager_handler_t handler;
    const uint8_t *flags; /* Optional count-byte array of KEEP and BACKGROUND bits. */
    uint8_t count, startup, history, cache;
    /* Optional non-mutating checks. A failed budget check refuses creation.
     * At a safe collection point, pressure evicts oldest cached pages first. */
    bool (*can_create)(void *ctx, uint8_t id);
    bool (*low_memory)(void *ctx);
} sgl_page_manager_config_t;

/* Caller-owned. Read current, depth and loaded only while initialized. */
typedef struct {
    const sgl_page_manager_config_t *config;
    void *ctx;
    uint8_t *storage;
    uint8_t current, depth, loaded;
    bool busy, pending;
} sgl_page_manager_t;

/**
 * @brief Build resident pages then activate startup. Roll back on failure.
 * @param manager Zero-initialized instance. Use all APIs on one GUI thread.
 * @param config Immutable policy, 1..254 pages, 0..255 history entries.
 * @param ctx Optional application context.
 * @param storage Exclusive buffer of SGL_PM_STORAGE(count, history) bytes.
 * @param bytes Available storage size.
 * @return SGL_PM_OK, SGL_PM_INVALID, SGL_PM_BUSY or SGL_PM_CREATE_FAILED.
 * @note All supplied pointers must remain valid until close.
 */
sgl_page_manager_result_t sgl_page_manager_init(sgl_page_manager_t *manager,
                                                const sgl_page_manager_config_t *config, void *ctx,
                                                uint8_t *storage, unsigned bytes);

/**
 * @brief Activate without changing history.
 * @param manager Initialized instance.
 * @param id Target index in [0, count). Showing the current page is a no-op.
 * @return SGL_PM_OK, SGL_PM_INVALID, SGL_PM_BUSY or SGL_PM_CREATE_FAILED.
 */
sgl_page_manager_result_t sgl_page_manager_show(sgl_page_manager_t *manager, uint8_t id);

/**
 * @brief Save the current ID, dropping the oldest if full. Zero capacity disables history.
 * @param manager Initialized instance.
 * @param id Target index in [0, count). Showing the current page is a no-op.
 * @return SGL_PM_OK, SGL_PM_INVALID, SGL_PM_BUSY or SGL_PM_CREATE_FAILED.
 */
sgl_page_manager_result_t sgl_page_manager_push(sgl_page_manager_t *manager, uint8_t id);

/**
 * @brief Pop one ID or return to startup if empty. Failure preserves history.
 * @param manager Initialized instance.
 * @return SGL_PM_OK, SGL_PM_INVALID, SGL_PM_BUSY or SGL_PM_CREATE_FAILED.
 */
sgl_page_manager_result_t sgl_page_manager_back(sgl_page_manager_t *manager);

/**
 * @brief Return to startup and clear history on success.
 * @param manager Initialized instance.
 * @return SGL_PM_OK, SGL_PM_INVALID, SGL_PM_BUSY or SGL_PM_CREATE_FAILED.
 */
sgl_page_manager_result_t sgl_page_manager_home(sgl_page_manager_t *manager);

/**
 * @brief Collect excess pages and handle memory pressure before dispatching ticks.
 * @param manager Initialized instance.
 * @param ms Elapsed milliseconds. Zero collects without dispatching ticks.
 * @return SGL_PM_OK, SGL_PM_INVALID or SGL_PM_BUSY.
 * @note Call after event dispatch and after all old page references have drained.
 */
sgl_page_manager_result_t sgl_page_manager_tick(sgl_page_manager_t *manager, uint32_t ms);

/**
 * @brief Release all inactive non-resident pages without changing history.
 * @param manager Initialized instance.
 * @return SGL_PM_OK, SGL_PM_INVALID or SGL_PM_BUSY.
 * @note Call after event dispatch and after all old page references have drained.
 */
sgl_page_manager_result_t sgl_page_manager_trim(sgl_page_manager_t *manager);

/**
 * @brief Leave the current page, destroy all pages and reset the instance.
 * @param manager Initialized instance.
 * @return SGL_PM_OK, SGL_PM_INVALID or SGL_PM_BUSY.
 * @note Call after event dispatch and after all old page references have drained.
 *       Switch to an unmanaged screen first when using sgl_obj_delete().
 */
sgl_page_manager_result_t sgl_page_manager_close(sgl_page_manager_t *manager);

#ifdef __cplusplus
}
#endif
#endif
