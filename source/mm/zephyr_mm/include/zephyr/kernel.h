#ifndef ZEPHYR_INCLUDE_KERNEL_H_
#define ZEPHYR_INCLUDE_KERNEL_H_

/* Minimal stand-in for Zephyr's <zephyr/kernel.h> used by the SGL
 * zephyr_mm backend. heap.c only needs the assert macro and configuration
 * symbols from it. Assertions are disabled to match SGL's default
 * CONFIG_SGL_LOG_LEVEL = 0.
 */

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <sgl_cfgfix.h>
#include <zephyr/sys/util.h>

#ifndef CONFIG_SYS_HEAP_ALLOC_LOOPS
#define CONFIG_SYS_HEAP_ALLOC_LOOPS 3
#endif

/* Do not auto-define CONFIG_SYS_HEAP_SMALL_ONLY here:
 * big_heap_chunks() in heap.h automatically selects the small (16-bit fields,
 * 4-byte chunk header) or big (32-bit fields, 8-byte chunk header) path based
 * on the actual heap size and pointer width. Forcing SMALL_ONLY on a 64-bit
 * host bypasses the sizeof(void *) > 4U check, leaving returned pointers only
 * 4-byte aligned and violating sys_heap's alignment guarantee.
 */

#ifndef __ASSERT
#define __ASSERT(cond, ...) ((void)0)
#endif

#endif /* ZEPHYR_INCLUDE_KERNEL_H_ */
