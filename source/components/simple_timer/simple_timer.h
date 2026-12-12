/* source/components/simple_timer/simple_timer.h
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
 * (based on MultiTimer v2, improved with automatic reload, repeat count,
 *  wrap safe 32 bit tick arithmetic, priority and an internal fixed block pool)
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

#ifndef SIMPLE_TIMER_H
#define SIMPLE_TIMER_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* -----------------------------------------------config start-------------------------------------------------*/

#define SIMPLE_TIMER_USE_ASSERT    0        // 0 = assertions off, 1 = assertions on
#define SIMPLE_TIMER_USE_MEM_POOL  1        // 1 = built-in fixed-block pool, 0 = SGL heap (sgl_malloc/sgl_free)
#define SIMPLE_TIMER_USE_USER_DATA 1        // 1 = keep user_data field and its set/get API, 0 = remove them
#define SIMPLE_TIMER_MAX_QUANTITY  8        // pool capacity (max concurrent timers), 1..32, pool mode only

/* -----------------------------------------------config end-------------------------------------------------*/

#define SIMPLE_TIMER_REPEAT_COUNT_MAX (0xfff)
#define SIMPLE_TIMER_REPEAT_INFINITE  SIMPLE_TIMER_REPEAT_COUNT_MAX

typedef enum
{
    TIMER_PRIORITY_LOW = 0,        // lowest priority
    TIMER_PRIORITY_MEDIUM,         // medium priority
    TIMER_PRIORITY_HIGH,           // high priority
    TIMER_PRIORITY_MAX,            // highest priority
} timer_priority_t;


/* simple_timer_t is an opaque type: the struct is defined inside simple_timer.c.
   Users only hold simple_timer_t* pointers; they cannot declare an instance and
   must not access the fields. */
typedef struct simple_timer simple_timer_t;
typedef void                (*simple_timer_cb_t)(simple_timer_t* timer);

simple_timer_t* simple_timer_create(void);
void            simple_timer_delete(simple_timer_t* timer);

bool simple_timer_start(simple_timer_t* timer);
void simple_timer_stop(simple_timer_t* timer);

void simple_timer_handler(void);

/* Parameters that must be set before starting a timer */
bool simple_timer_set_callback(simple_timer_t* timer, simple_timer_cb_t cb);
bool simple_timer_set_interval(simple_timer_t* timer, uint16_t interval);

/* Optional parameters */
bool simple_timer_set_repeat_count(simple_timer_t* timer, uint16_t count);
bool simple_timer_set_priority(simple_timer_t* timer, timer_priority_t priority);
void simple_timer_set_auto_free(simple_timer_t* timer, bool auto_free);

#if SIMPLE_TIMER_USE_USER_DATA
void simple_timer_set_user_data(simple_timer_t* timer, void* user_data);
#endif

uint16_t         simple_timer_get_repeat_count(simple_timer_t* timer);
timer_priority_t simple_timer_get_priority(simple_timer_t* timer);
uint16_t         simple_timer_get_interval(simple_timer_t* timer);
bool             simple_timer_get_auto_free(simple_timer_t* timer);
bool             simple_timer_get_active(simple_timer_t* timer);

#if SIMPLE_TIMER_USE_USER_DATA
void* simple_timer_get_user_data(simple_timer_t* timer);
#endif

#ifdef __cplusplus
}
#endif

#endif        // SIMPLE_TIMER_H
