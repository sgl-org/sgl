/* tests/page_manager/navigation.c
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

#include <sgl_page_manager.h>
#undef NDEBUG
#include <assert.h>

typedef struct {
    sgl_page_manager_t m;
    unsigned creates, destroys, ticks[254];
    uint8_t fail, denied;
    unsigned limit;
    bool alive[254];
} test_t;

/** @brief Reject one page to simulate a failed memory budget check. */
static bool admit(void *ctx, uint8_t id) { return ((test_t *)ctx)->denied != id; }

/** @brief Simulate pressure until the live page count reaches the limit. */
static bool pressure(void *ctx)
{
    test_t *t = ctx;
    return t->m.loaded > t->limit;
}

/** @brief Check callback ordering, ownership and protection against reentry. */
static bool observe(void *ctx, uint8_t id, sgl_page_manager_event_t event, uint32_t ms)
{
    test_t *t = ctx;
    assert(id < 254 && sgl_page_manager_home(&t->m) == SGL_PM_BUSY);
    if (event == SGL_PM_CREATE) {
        assert(!t->alive[id]);
        if (id == t->fail) {
            return false;
        }
        t->alive[id] = true;
        t->creates++;
    }
    else {
        assert(t->alive[id]);
        if (event == SGL_PM_DESTROY) {
            t->alive[id] = false;
            t->destroys++;
        }
        if (event == SGL_PM_TICK) {
            t->ticks[id] += ms;
        }
        if (event == SGL_PM_LOAD || event == SGL_PM_ENTER || event == SGL_PM_LEAVE) {
            assert(t->m.current == id);
        }
    }
    return true;
}

/** @brief Exercise failed transitions, history overflow, cache hits and pressure. */
int main(void)
{
    test_t t = {0};
    sgl_page_manager_t *m = &t.m;
    uint8_t flags[] = {SGL_PM_KEEP | SGL_PM_BACKGROUND, SGL_PM_KEEP, 0, 0};
    uint8_t buf[SGL_PM_STORAGE(4, 2)];
    sgl_page_manager_config_t c = {observe, flags, 4, 0, 2, 1, admit, pressure};
    t.denied = SGL_PM_NONE;
    t.limit = 4;
    t.fail = 1;
    assert(sgl_page_manager_init(m, &c, &t, buf, 5) == SGL_PM_INVALID);
    assert(sgl_page_manager_init(m, &c, &t, buf, 6) == SGL_PM_CREATE_FAILED && t.destroys == 1);
    flags[1] = 0;
    t.fail = SGL_PM_NONE;
    assert(!sgl_page_manager_init(m, &c, &t, buf, 6));
    assert(sgl_page_manager_show(m, 4) == SGL_PM_INVALID);
    assert(!sgl_page_manager_push(m, 1) && !sgl_page_manager_push(m, 1) && m->depth == 1);
    assert(!sgl_page_manager_push(m, 2) && !sgl_page_manager_push(m, 3) && m->loaded == 4 && m->depth == 2);
    assert(!sgl_page_manager_tick(m, 10) && !t.alive[1] && t.alive[2]);
    assert(t.ticks[0] == 10 && t.ticks[2] == 0 && t.ticks[3] == 10);
    assert(!sgl_page_manager_back(m) && m->current == 2 && !sgl_page_manager_trim(m) && m->loaded == 2);
    t.fail = 1;
    assert(sgl_page_manager_back(m) == SGL_PM_CREATE_FAILED && m->current == 2 && m->depth == 1);
    t.fail = SGL_PM_NONE;
    assert(!sgl_page_manager_back(m) && m->current == 1 && !m->depth);
    assert(!sgl_page_manager_back(m) && !m->current);
    assert(!sgl_page_manager_push(m, 2) && !sgl_page_manager_show(m, 0) && m->depth == 1);
    assert(!sgl_page_manager_home(m) && !m->depth && !sgl_page_manager_close(m));
    c.cache = 2;
    assert(!sgl_page_manager_init(m, &c, &t, buf, 6));
    assert(!sgl_page_manager_push(m, 1) && !sgl_page_manager_push(m, 2) && !sgl_page_manager_push(m, 3));
    assert(!sgl_page_manager_show(m, 1) && !sgl_page_manager_tick(m, 0) && m->loaded == 4);
    t.limit = 3;
    assert(!sgl_page_manager_tick(m, 0) && !t.alive[2] && t.alive[3]);
    t.denied = 2;
    assert(sgl_page_manager_push(m, 2) == SGL_PM_CREATE_FAILED && m->current == 1 && m->depth == 2);
    t.limit = 0;
    assert(!sgl_page_manager_tick(m, 0) && m->loaded == 2 && t.alive[0] && t.alive[1]);
    assert(!sgl_page_manager_close(m));
    t.denied = SGL_PM_NONE;
    c.history = c.cache = 0;
    c.flags = NULL;
    assert(!sgl_page_manager_init(m, &c, &t, buf, 4));
    for (unsigned i = 1; i <= 10000; ++i) {
        assert(!sgl_page_manager_push(m, i % 4) && !m->depth && m->loaded == 2);
        assert(!sgl_page_manager_tick(m, 0) && m->loaded == 1);
    }
    assert(!sgl_page_manager_close(m) && t.creates == t.destroys);
    assert(sgl_page_manager_close(m) == SGL_PM_INVALID);
    /* Exercise the highest valid cache rank and a full 255-entry history. */
    uint8_t large[SGL_PM_STORAGE(254, 255)];
    c.count = 254;
    c.history = 255;
    c.cache = 1;
    c.low_memory = NULL;
    assert(!sgl_page_manager_init(m, &c, &t, large, sizeof(large)));
    for (unsigned i = 1; i <= 256; ++i) {
        assert(!sgl_page_manager_push(m, i % 254));
    }
    assert(m->depth == 255 && m->loaded == 254);
    assert(!sgl_page_manager_tick(m, 0) && m->loaded == 2 && t.alive[1] && t.alive[2]);
    for (unsigned i = 255; i; --i) {
        assert(!sgl_page_manager_back(m) && m->current == i % 254);
    }
    assert(!m->depth && !sgl_page_manager_close(m) && t.creates == t.destroys);
    return 0;
}
