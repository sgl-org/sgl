/* source/components/simple_timer/simple_timer.c
 *
 * MIT License
 *
 * Copyright(c) 2023-present All contributors of SGL
 * Document reference link: https://sgl-docs.readthedocs.io
 *
 * A light weight software timer component, kept apart from the built-in
 * components/timer (two level timing wheel) so that both implementations can
 * coexist: the API, the memory model and the feature set of this component are
 * fully independent from sgl_timer_*.
 *
 * Ported from: https://gitee.com/teletubbies-die-of-murder/simple_timer
 * Only the ports at the bottom of this file are wired to SGL: the tick comes
 * from sgl_tick_get() and the optional dynamic allocator from sgl_malloc() /
 * sgl_free(). Everything else is the original algorithm: the timers are kept in
 * a list sorted by deadline, so the handler only looks at the head, and every
 * time comparison is wrap safe.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include "simple_timer.h"
#include <string.h>
#include <sgl_core.h>
#include <sgl_mm.h>

#if SIMPLE_TIMER_USE_MEM_POOL && ((SIMPLE_TIMER_MAX_QUANTITY < 1) || (SIMPLE_TIMER_MAX_QUANTITY > 32))
#    error "SIMPLE_TIMER_MAX_QUANTITY must be 1..32 when SIMPLE_TIMER_USE_MEM_POOL is enabled"
#endif

struct simple_timer
{
    struct simple_timer* next;
    simple_timer_cb_t    callback;
#if SIMPLE_TIMER_USE_USER_DATA
    void* user_data;
#endif
    uint32_t deadline;
    uint16_t interval;
    uint16_t count     : 12; /* remaining firing count, SIMPLE_TIMER_REPEAT_INFINITE = forever */
    uint16_t priority  : 2;  /* priority level (0-3, higher = served first on equal deadline) */
    uint16_t active    : 1;  /* running flag: set by start(), cleared by stop()/exhaustion */
    uint16_t auto_free : 1;  /* release the block automatically when the count runs out */
};

#if SIMPLE_TIMER_USE_MEM_POOL
static simple_timer_t g_timer_pool[SIMPLE_TIMER_MAX_QUANTITY] = { 0 }; /* timer block pool */
static uint32_t       g_pool_bitmap                           = 0;     /* occupancy map: bit i set = g_timer_pool[i] in use */
#endif

static simple_timer_t* g_timer_list   = NULL;  /* head of the list, sorted by deadline */
static simple_timer_t* g_executing    = NULL;  /* timer whose callback is running right now */
static bool            g_self_deleted = false; /* delete() hit the running timer, free deferred */

void simple_timer_assert_port(const char* file, uint32_t line)
{
    (void)file;
    (void)line;
    SGL_LOG_ERROR("simple_timer assert: %s:%u", file, (unsigned int)line);
    while (1)
    {
    };
}

#define SIMPLE_TIMER_ASSERT(expr)                         \
    do                                                    \
    {                                                     \
        if (!(expr))                                      \
            simple_timer_assert_port(__FILE__, __LINE__); \
    } while (0)

/*-----------------------------------------------port start-------------------------------------------------*/

/**
 * @brief  Tick source of the component.
 * @return Current SGL system tick in milliseconds.
 */
uint32_t simple_timer_get_tick_port(void)
{
    return sgl_tick_get();
}

/**
 * @brief  Allocate one timer block.
 * @param  size request size, the fixed block pool ignores it.
 * @return Pointer of the block, or NULL when no block is available.
 */
void* simple_timer_malloc_port(uint32_t size)
{
#if SIMPLE_TIMER_USE_MEM_POOL
    uint32_t i;
    uint32_t mask;

    (void)size; /* the pool only serves simple_timer_t blocks, so size is unused */

    // if (size != (uint32_t)sizeof(simple_timer_t))
    // {
    //     return NULL; /* the pool only holds one block size */
    // }

    for (i = 0; i < SIMPLE_TIMER_MAX_QUANTITY; i++)
    {
        mask = (uint32_t)1u << i;
        if ((g_pool_bitmap & mask) == 0)
        {
            g_pool_bitmap |= mask; /* mark as allocated */
            return &g_timer_pool[i];
        }
    }
    return NULL; /* pool exhausted */
#else
    return sgl_malloc(size);
#endif
}

/**
 * @brief  Release one timer block.
 * @param  ptr block returned by simple_timer_malloc_port().
 */
void simple_timer_free_port(void* ptr)
{
#if SIMPLE_TIMER_USE_MEM_POOL
    uint32_t i;

    // if (ptr == NULL)
    // {
    //     return;
    // }

    for (i = 0; i < SIMPLE_TIMER_MAX_QUANTITY; i++)
    {
        if ((void*)&g_timer_pool[i] == ptr)
        {
            g_pool_bitmap &= ~((uint32_t)1u << i);
            return;
        }
    }
#else
    sgl_free(ptr);
#endif
}

/*-----------------------------------------------port end-------------------------------------------------*/

static void simple_timer_insert_sorted(simple_timer_t* timer)
{
    simple_timer_t** insert_pos = &g_timer_list; /* points to the pointer that has to be updated */
    int32_t          deadline_diff;
    while (*insert_pos != NULL)
    {
        /* Unsigned difference then signed cast: negative = existing node expires earlier,
           positive = later, 0 = same deadline (then the higher priority goes first) */
        deadline_diff = (int32_t)((*insert_pos)->deadline - timer->deadline);
        if (deadline_diff < 0 || (deadline_diff == 0 && (*insert_pos)->priority >= timer->priority))
            insert_pos = &(*insert_pos)->next; /* earlier deadline, or same deadline with >= priority: skip */
        else                                   /* later deadline, or same deadline with lower priority: insert here */
            break;
    }
    timer->next = *insert_pos; /* new node points to the node we stopped at */
    *insert_pos = timer;       /* previous node (or the head) now points to the new node */
}

static bool simple_timer_unlink(simple_timer_t* timer)
{
    simple_timer_t** pos = &g_timer_list;
    while (*pos != NULL && *pos != timer)
    {
        pos = &(*pos)->next;
    }
    if (*pos == NULL)
    {
        return false; /* timer not found in list */
    }
    *pos        = timer->next;
    timer->next = NULL;
    return true;
}

/**
 * @brief  Allocate a timer from the memory pool (or the SGL heap).
 * @return Pointer to the timer, or NULL when no block is available.
 * @note   The block is zeroed and the repeat count is preset to
 *         SIMPLE_TIMER_REPEAT_INFINITE, so start() can be called right after configuration.
 */
simple_timer_t* simple_timer_create(void)
{
    simple_timer_t* timer = (simple_timer_t*)simple_timer_malloc_port(sizeof(simple_timer_t));
    if (timer == NULL)
    {
        return NULL;
    }
    memset(timer, 0, sizeof(simple_timer_t));
    timer->count = SIMPLE_TIMER_REPEAT_INFINITE; /* default: repeat forever until changed */
    return timer;
}

/**
 * @brief Release a timer and give its block back to the allocator.
 * @param timer Timer created by simple_timer_create(); NULL is ignored.
 * @note  Safe inside the timer's own callback: the free is deferred until the handler
 *        has finished with the struct.
 * @warning The pointer is invalid after this call; never use it again.
 */
void simple_timer_delete(simple_timer_t* timer)
{
#if SIMPLE_TIMER_USE_ASSERT
    SIMPLE_TIMER_ASSERT(timer);
#endif

    /* NULL guard: must also be safe when SIMPLE_TIMER_USE_ASSERT is 0 */
    if (timer == NULL)
    {
        return;
    }

    simple_timer_stop(timer);

    /* Executing its own callback: only flag it, the handler frees it afterwards */
    if (timer == g_executing)
    {
        g_self_deleted = true;
        return;
    }

    simple_timer_free_port(timer);
}

/**
 * @brief Start a timer: compute its deadline and insert it into the sorted list.
 * @param timer Timer to start.
 * @return true on success, false if the interval is 0, the callback is NULL, the repeat
 *         count is exhausted, the timer is already running, or it is the timer currently
 *         executing its own callback.
 */
bool simple_timer_start(simple_timer_t* timer)
{
#if SIMPLE_TIMER_USE_ASSERT
    SIMPLE_TIMER_ASSERT(timer);
#endif

    /* Preconditions: not running, interval and callback configured, count remaining */
    if (timer->active || timer->interval == 0 || timer->callback == NULL || timer->count == 0)
    {
        return false;
    }

    /* The current timer was already unlinked by the handler; re-inserting it here would
       make the handler insert the same node twice and create a self-loop in the list */
    if (timer == g_executing)
    {
        return false;
    }

    timer->next     = NULL;
    timer->active   = true;
    timer->deadline = simple_timer_get_tick_port() + timer->interval;
    simple_timer_insert_sorted(timer);
    return true;
}

/**
 * @brief Stop a running timer: unlink it from the list and clear the active flag.
 * @param timer Timer to stop; NULL is ignored.
 * @note  All configuration is kept, so the timer can be started again without
 *        re-setting anything.
 */
void simple_timer_stop(simple_timer_t* timer)
{
#if SIMPLE_TIMER_USE_ASSERT
    SIMPLE_TIMER_ASSERT(timer);
#endif

    if (timer == NULL)
    {
        return;
    }
    simple_timer_unlink(timer);
    timer->next   = NULL;
    timer->active = false;
}

/**
 * @brief Set how many times the timer fires.
 * @param timer Timer to configure.
 * @param count 1 .. SIMPLE_TIMER_REPEAT_INFINITE (0xFFF).
 * @return true on success, false if count is out of range.
 * @note  Also used to re-arm a timer whose repeat count was exhausted.
 */
bool simple_timer_set_repeat_count(simple_timer_t* timer, uint16_t count)
{
#if SIMPLE_TIMER_USE_ASSERT
    SIMPLE_TIMER_ASSERT(timer);
#endif
    if (count == 0 || count > SIMPLE_TIMER_REPEAT_INFINITE)
    {
        return false;
    }
    timer->count = count;
    return true;
}

/**
 * @brief  Get the remaining firing count.
 * @param  timer Timer to query.
 * @return Remaining count; SIMPLE_TIMER_REPEAT_INFINITE means "repeat forever".
 */
uint16_t simple_timer_get_repeat_count(simple_timer_t* timer)
{
#if SIMPLE_TIMER_USE_ASSERT
    SIMPLE_TIMER_ASSERT(timer);
#endif
    return timer->count;
}

/**
 * @brief Set the timer priority.
 * @param timer Timer to configure.
 * @param priority TIMER_PRIORITY_LOW .. TIMER_PRIORITY_MAX.
 * @return true (the value is stored as is; values above TIMER_PRIORITY_MAX are truncated
 *         by the 2-bit field).
 * @note  The list is NOT re-ordered here: a running timer picks up the new priority when
 *        it reloads after its next firing.
 */
bool simple_timer_set_priority(simple_timer_t* timer, timer_priority_t priority)
{
#if SIMPLE_TIMER_USE_ASSERT
    SIMPLE_TIMER_ASSERT(timer);
#endif
    timer->priority = priority;
    return true;
}

/**
 * @brief  Get the timer priority.
 * @param  timer Timer to query.
 * @return Current priority level.
 */
timer_priority_t simple_timer_get_priority(simple_timer_t* timer)
{
#if SIMPLE_TIMER_USE_ASSERT
    SIMPLE_TIMER_ASSERT(timer);
#endif
    return (timer_priority_t)timer->priority;
}

/**
 * @brief Set the timer period.
 * @param timer Timer to configure.
 * @param interval Period in milliseconds, must be non-zero.
 * @return true on success, false if interval is 0.
 * @note  A running timer finishes its current period first; the new interval applies
 *        from the next reload.
 */
bool simple_timer_set_interval(simple_timer_t* timer, uint16_t interval)
{
#if SIMPLE_TIMER_USE_ASSERT
    SIMPLE_TIMER_ASSERT(timer);
#endif
    if (interval == 0)
    {
        return false;
    }
    timer->interval = interval;
    return true;
}

/**
 * @brief  Get the timer period.
 * @param  timer Timer to query.
 * @return Current period in milliseconds.
 */
uint16_t simple_timer_get_interval(simple_timer_t* timer)
{
#if SIMPLE_TIMER_USE_ASSERT
    SIMPLE_TIMER_ASSERT(timer);
#endif
    return timer->interval;
}

/**
 * @brief Replace the timer callback.
 * @param timer Timer to configure.
 * @param cb New callback, must be non-NULL.
 * @return true on success, false if cb is NULL.
 * @note  Takes effect on the next firing.
 */
bool simple_timer_set_callback(simple_timer_t* timer, simple_timer_cb_t cb)
{
#if SIMPLE_TIMER_USE_ASSERT
    SIMPLE_TIMER_ASSERT(timer);
#endif
    if (cb == NULL)
    {
        return false;
    }
    timer->callback = cb;
    return true;
}

#if SIMPLE_TIMER_USE_USER_DATA

/**
 * @brief Attach a user context to the timer.
 * @param timer Timer to configure.
 * @param user_data Context read back by simple_timer_get_user_data().
 * @note  Compiled out when SIMPLE_TIMER_USE_USER_DATA is 0.
 */
void simple_timer_set_user_data(simple_timer_t* timer, void* user_data)
{
#    if SIMPLE_TIMER_USE_ASSERT
    SIMPLE_TIMER_ASSERT(timer);
#    endif
    timer->user_data = user_data;
}


/**
 * @brief  Get the user context attached to the timer.
 * @param  timer Timer to query.
 * @return Stored context, or NULL if never set.
 */
void* simple_timer_get_user_data(simple_timer_t* timer)
{
#    if SIMPLE_TIMER_USE_ASSERT
    SIMPLE_TIMER_ASSERT(timer);
#    endif
    return timer->user_data;
}
#endif /* SIMPLE_TIMER_USE_USER_DATA */

/**
 * @brief  Check whether the timer is running.
 * @param  timer Timer to query.
 * @return true while started and neither stopped nor exhausted.
 */
bool simple_timer_get_active(simple_timer_t* timer)
{
#if SIMPLE_TIMER_USE_ASSERT
    SIMPLE_TIMER_ASSERT(timer);
#endif
    return timer->active;
}

/**
 * @brief Set whether the block frees itself when the repeat count runs out.
 * @param timer Timer to configure.
 * @param auto_free true for one-shot timers that release their own memory.
 * @warning After the automatic release the pointer is invalid; never touch it again.
 */
void simple_timer_set_auto_free(simple_timer_t* timer, bool auto_free)
{
#if SIMPLE_TIMER_USE_ASSERT
    SIMPLE_TIMER_ASSERT(timer);
#endif
    timer->auto_free = auto_free;
}

/**
 * @brief  Get the auto_free flag.
 * @param  timer Timer to query.
 * @return true if the block frees itself when the repeat count runs out.
 */
bool simple_timer_get_auto_free(simple_timer_t* timer)
{
#if SIMPLE_TIMER_USE_ASSERT
    SIMPLE_TIMER_ASSERT(timer);
#endif
    return timer->auto_free;
}

/**
 * @brief Fire every timer whose deadline has passed.
 * @note  The list is sorted by deadline, so only the head is checked: if it has not
 *        expired, none of the others has either.
 * @note  Must be called periodically, faster than the smallest interval.
 * @note  Inside a callback, any setter, stop() and delete() on the current timer are safe;
 *        start() on the current timer is rejected and direct field access is not allowed.
 */
void simple_timer_handler(void)
{
    simple_timer_t* timer;
    uint32_t        current_tick;

    current_tick = simple_timer_get_tick_port();
    while (g_timer_list != NULL && (int32_t)(current_tick - g_timer_list->deadline) >= 0)
    {
        timer        = g_timer_list; /* take the earliest-deadline node off the list */
        g_timer_list = timer->next;

        g_executing = timer; /* which timer is running, so delete()/start() can detect "self" */
        timer->callback(timer);
        g_executing = NULL; /* callback done: no timer is executing anymore */

        /* Stopped or deleted inside its own callback (delete() always calls stop() first) */
        if (!timer->active)
        {
            if (g_self_deleted) /* delete() deferred the free until now: release the block */
            {
                g_self_deleted = false;
                simple_timer_free_port(timer);
            }
            continue;
        }

        /* Repeat count exhausted: free the block if auto_free, otherwise just stop
           (configuration is kept, so it can be started again) */
        if (timer->count != SIMPLE_TIMER_REPEAT_INFINITE && --timer->count == 0)
        {
            if (timer->auto_free)
                simple_timer_free_port(timer);
            else
                timer->active = false;
            continue;
        }

        /* Auto-reload: compute the next deadline and put it back in sorted position */
        timer->deadline = simple_timer_get_tick_port() + timer->interval;
        simple_timer_insert_sorted(timer);
    }
}
