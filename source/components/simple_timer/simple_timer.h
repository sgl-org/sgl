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
#define SIMPLE_TIMER_USE_MEM_POOL  1        // 1 = built-in fixed-block pool, 0 = user-provided allocator ports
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
