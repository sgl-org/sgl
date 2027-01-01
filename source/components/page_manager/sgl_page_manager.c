/* source/components/page_manager/sgl_page_manager.c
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

#include <sgl_config.h>
#if CONFIG_SGL_PAGE_MANAGER
#include <sgl_page_manager.h>
#include <string.h>

enum { EMPTY = 0, LIVE = 1 }; /* 2 is newest. Larger ranks are older. */
typedef enum { SHOW, PUSH, BACK, HOME } route_t;

/**
 * @brief Read optional page policy.
 * @param m Initialized manager.
 * @param id Page index.
 * @return Page flags.
 */
static uint8_t flags(const sgl_page_manager_t *m, uint8_t id)
{
    return m->config->flags ? m->config->flags[id] : 0;
}

/**
 * @brief Build before committing history or leaving the previous page.
 * @param m Initialized manager.
 * @param id Page index.
 * @return True if the page is ready.
 */
static bool ensure(sgl_page_manager_t *m, uint8_t id)
{
    if (m->storage[id] != EMPTY) {
        return true;
    }
    if (m->config->can_create && !m->config->can_create(m->ctx, id)) {
        return false;
    }
    if (!m->config->handler(m->ctx, id, SGL_PM_CREATE, 0)) {
        return false;
    }
    m->storage[id] = LIVE;
    ++m->loaded;
    return true;
}

/**
 * @brief Release pages outside the retained cache.
 * @param m Initialized manager.
 * @param keep Number of recently visited pages to retain.
 * @param include_live Also destroy active and resident pages during shutdown.
 * @return None.
 */
static void collect(sgl_page_manager_t *m, uint8_t keep, bool include_live)
{
    for (unsigned i = 0; i < m->config->count; ++i) {
        uint8_t age = m->storage[i];
        if (age && (include_live || age > 1u + keep)) {
            m->config->handler(m->ctx, (uint8_t)i, SGL_PM_DESTROY, 0);
            m->storage[i] = EMPTY;
            --m->loaded;
        }
    }
    m->pending = false;
}

/**
 * @brief Switch pages and compact cache ranks on a hit.
 * @param m Initialized manager.
 * @param id Page index for SHOW and PUSH.
 * @param op Navigation operation.
 * @return Navigation result.
 */
static sgl_page_manager_result_t route(sgl_page_manager_t *m, uint8_t id, route_t op)
{
    if (!m || !m->config) {
        return SGL_PM_INVALID;
    }
    if (m->busy) {
        return SGL_PM_BUSY;
    }
    const sgl_page_manager_config_t *c = m->config;
    uint8_t *history = m->storage + c->count;
    uint8_t prev = m->current;
    if (op == HOME) {
        id = c->startup;
    }
    if (op == BACK) {
        id = m->depth ? history[m->depth - 1] : c->startup;
    }
    if (id >= c->count) {
        return SGL_PM_INVALID;
    }
    m->busy = true;
    if (!ensure(m, id)) {
        m->busy = false;
        return SGL_PM_CREATE_FAILED;
    }
    if (op == HOME) {
        m->depth = 0;
    }
    if (op == BACK && m->depth) {
        --m->depth;
    }
    if (prev != id) {
        if (op == PUSH && c->history) {
            if (m->depth == c->history) {
                --m->depth;
                /* A short byte queue does not need a separate memmove dependency. */
                for (unsigned i = 0; i < m->depth; ++i) {
                    history[i] = history[i + 1];
                }
            }
            history[m->depth++] = prev;
        }
        if (prev != SGL_PM_NONE) {
            c->handler(m->ctx, prev, SGL_PM_LEAVE, 0);
        }
        /* Remove the destination from the LRU order before ranking the old page.
         * Even if several routes precede collection, at most count - 1 pages age. */
        uint8_t hit = m->storage[id];
        m->storage[id] = LIVE;
        bool cache_prev = prev != SGL_PM_NONE && !(flags(m, prev) & SGL_PM_KEEP);
        if (hit > LIVE || cache_prev) {
            for (unsigned i = 0; i < c->count; ++i) {
                unsigned age = m->storage[i];
                if (age <= LIVE) {
                    continue;
                }
                if (hit > LIVE && age > hit) {
                    --age;
                }
                m->storage[i] = (uint8_t)(age + cache_prev);
            }
        }
        if (cache_prev) {
            m->storage[prev] = 2;
            m->pending = true;
        }
        m->current = id;
        c->handler(m->ctx, id, SGL_PM_LOAD, 0);
        c->handler(m->ctx, id, SGL_PM_ENTER, 0);
    }
    m->busy = false;
    return SGL_PM_OK;
}

sgl_page_manager_result_t sgl_page_manager_init(sgl_page_manager_t *manager,
                                                const sgl_page_manager_config_t *config, void *ctx,
                                                uint8_t *storage, unsigned bytes)
{
    if (!manager || !config || !config->handler || !storage || !config->count || config->count == SGL_PM_NONE ||
        config->startup >= config->count || bytes < (unsigned)SGL_PM_STORAGE(config->count, config->history)) {
        return SGL_PM_INVALID;
    }
    if (manager->busy || manager->config) {
        return SGL_PM_BUSY;
    }
    *manager = (sgl_page_manager_t){
        .config = config, .ctx = ctx, .storage = storage, .current = SGL_PM_NONE, .busy = true};
    memset(storage, 0, config->count);
    for (uint8_t i = 0; i < config->count; ++i) {
        if ((flags(manager, i) & SGL_PM_KEEP) && !ensure(manager, i)) {
            goto failed;
        }
    }
    manager->busy = false;
    if (route(manager, config->startup, SHOW) == SGL_PM_OK) {
        return SGL_PM_OK;
    }
    manager->busy = true;
failed:
    collect(manager, 0, true);
    *manager = (sgl_page_manager_t){0};
    return SGL_PM_CREATE_FAILED;
}

sgl_page_manager_result_t sgl_page_manager_show(sgl_page_manager_t *manager, uint8_t id)
{
    return route(manager, id, SHOW);
}
sgl_page_manager_result_t sgl_page_manager_push(sgl_page_manager_t *manager, uint8_t id)
{
    return route(manager, id, PUSH);
}
sgl_page_manager_result_t sgl_page_manager_back(sgl_page_manager_t *manager) { return route(manager, 0, BACK); }
sgl_page_manager_result_t sgl_page_manager_home(sgl_page_manager_t *manager) { return route(manager, 0, HOME); }

sgl_page_manager_result_t sgl_page_manager_tick(sgl_page_manager_t *manager, uint32_t ms)
{
    if (!manager || !manager->config) {
        return SGL_PM_INVALID;
    }
    if (manager->busy) {
        return SGL_PM_BUSY;
    }
    manager->busy = true;
    if (manager->pending) {
        collect(manager, manager->config->cache, false);
    }
    /* Only reclaim at a caller-designated safe point, never in a button callback. */
    while (manager->config->low_memory && manager->config->low_memory(manager->ctx)) {
        uint8_t oldest = LIVE;
        for (unsigned i = 0; i < manager->config->count; ++i) {
            if (manager->storage[i] > oldest) {
                oldest = manager->storage[i];
            }
        }
        if (oldest == LIVE) {
            break;
        }
        collect(manager, oldest - 2u, false);
    }
    if (ms) {
        for (uint8_t i = 0; i < manager->config->count; ++i) {
            if (manager->storage[i] && (i == manager->current || (flags(manager, i) & SGL_PM_BACKGROUND))) {
                manager->config->handler(manager->ctx, i, SGL_PM_TICK, ms);
            }
        }
    }
    manager->busy = false;
    return SGL_PM_OK;
}

sgl_page_manager_result_t sgl_page_manager_trim(sgl_page_manager_t *manager)
{
    if (!manager || !manager->config) {
        return SGL_PM_INVALID;
    }
    if (manager->busy) {
        return SGL_PM_BUSY;
    }
    manager->busy = true;
    collect(manager, 0, false);
    manager->busy = false;
    return SGL_PM_OK;
}

sgl_page_manager_result_t sgl_page_manager_close(sgl_page_manager_t *manager)
{
    if (!manager || !manager->config) {
        return SGL_PM_INVALID;
    }
    if (manager->busy) {
        return SGL_PM_BUSY;
    }
    manager->busy = true;
    manager->config->handler(manager->ctx, manager->current, SGL_PM_LEAVE, 0);
    collect(manager, 0, true);
    *manager = (sgl_page_manager_t){0};
    return SGL_PM_OK;
}

#endif
