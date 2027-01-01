#ifndef ZEPHYR_INCLUDE_SYS_MEM_STATS_H_
#define ZEPHYR_INCLUDE_SYS_MEM_STATS_H_

/* Minimal copy of Zephyr's sys_memory_stats declaration.
 * Only referenced by sys_heap.h when CONFIG_SYS_HEAP_RUNTIME_STATS is enabled.
 */

#include <stddef.h>

struct sys_memory_stats {
	size_t free_bytes;
	size_t allocated_bytes;
	size_t max_allocated_bytes;
};

#endif /* ZEPHYR_INCLUDE_SYS_MEM_STATS_H_ */
