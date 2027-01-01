#ifndef ZEPHYR_INCLUDE_SYS_UTIL_H_
#define ZEPHYR_INCLUDE_SYS_UTIL_H_

/* Minimal subset of Zephyr's <zephyr/sys/util.h>.
 * Provides only the macros used by Zephyr's sys_heap implementation.
 */

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <zephyr/types.h>

#ifndef BIT
#define BIT(n) (1UL << (n))
#endif

#ifndef BIT_MASK
#define BIT_MASK(n) (BIT(n) - 1UL)
#endif

#ifndef MAX
#define MAX(a, b) (((a) > (b)) ? (a) : (b))
#endif

#ifndef MIN
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#endif

/* Use uintptr_t instead of Zephyr's original unsigned long: on LLP64
 * (64-bit Windows) unsigned long is only 32 bits and truncates pointers;
 * uintptr_t has the same width as a pointer and adapts automatically to
 * 32/64-bit and LLP64/LP64 platforms.
 */
#ifndef ROUND_UP
#define ROUND_UP(x, align)                                   \
	((((uintptr_t)(x) + ((uintptr_t)(align) - 1)) /          \
	  (uintptr_t)(align)) * (uintptr_t)(align))
#endif

#ifndef ROUND_DOWN
#define ROUND_DOWN(x, align)                                 \
	(((uintptr_t)(x) / (uintptr_t)(align)) * (uintptr_t)(align))
#endif

/* Zephyr-style IS_ENABLED()/IF_ENABLED(): treat an undefined CONFIG_* as 0
 * and a CONFIG_* defined to 1 as enabled.
 */
#define Z_IS_ENABLED1(config_macro) Z_IS_ENABLED2(_XXXX##config_macro)
#define _XXXX1 _YYYY,
#define Z_IS_ENABLED2(one_or_two_args) Z_IS_ENABLED3(one_or_two_args 1, 0)
#define Z_IS_ENABLED3(ignore_this, val, ...) val
#define IS_ENABLED(config_macro) Z_IS_ENABLED1(config_macro)

#define Z_COND_CODE_1(_flag, _if_1_code, _else_code) \
	__COND_CODE(_XXXX##_flag, _if_1_code, _else_code)
#define __COND_CODE(one_or_two_args, _if_code, _else_code) \
	__GET_ARG2_DEBRACKET(one_or_two_args _if_code, _else_code)
#define __GET_ARG2_DEBRACKET(ignore_this, val, ...) __DEBRACKET val
#define __DEBRACKET(...) __VA_ARGS__
#define COND_CODE_1(_flag, _if_1_code, _else_code) \
	Z_COND_CODE_1(_flag, _if_1_code, _else_code)
#define IF_ENABLED(_flag, _code) COND_CODE_1(_flag, _code, ())

#endif /* ZEPHYR_INCLUDE_SYS_UTIL_H_ */
