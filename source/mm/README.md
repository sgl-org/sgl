# 内存分配算法内存池大小范围说明

各算法通过 `CONFIG_SGL_HEAP_MEMORY_SIZE` 定义静态内存池 `sgl_mem_pool` 的大小。每个算法的适配文件（`*/sgl_mm.c`）都会在编译期检查该值是否满足算法的硬性限制，不满足时通过 `#error` 输出错误信息并中止编译。

> 下表中的数值以默认配置为例：`LWMEM_CFG_ALIGN_NUM = 4`、`UMM_BLOCK_BODY_SIZE = 8`、`LWMEM_CFG_FULL = 1`；未开启 `LWMEM_CFG_ENABLE_STATS` 与 `CONFIG_SYS_HEAP_SMALL_ONLY`。

## 范围总览

| 算法 | 最小值 | 最大值 | 检查位置 |
| --- | --- | --- | --- |
| `lwmem` | 32 位：19 字节<br>64 位：35 字节 | 32 位：`2^31 - 1`（约 2GB）<br>64 位：`2^63 - 1` | `lwmem/sgl_mm.c` |
| `tlsf` | 32 位：436 字节（512~567 会报错）<br>64 位：1376 字节 | 32 位：`2147486975` 字节<br>64 位：`9223372036854790679` 字节 | `tlsf/sgl_mm.c` |
| `mtlsf` | 2048 字节（`MEM_MIN_POOL_SIZE`） | 32 位：`< 2^37`<br>64 位：`< 2^38`（`274877906943` 字节） | `mtlsf/sgl_mm.c` |
| `umm_malloc` | 64 字节（8 个块） | 262143 字节（32767 个块） | `umm_malloc/sgl_mm.c` |
| `zephyr_mm` | big heap：70 字节<br>small heap：58 字节 | 默认（32 位块字段）：`17179869183` 字节<br>强制 `CONFIG_SYS_HEAP_SMALL_ONLY`：`262143` 字节 | `zephyr_mm/sgl_mm.c` |
| `freertos_mm` | 32 位：31 字节<br>64 位：47 字节 | 32 位：`2^31 - 1`（`2147483647`）<br>64 位：`2^63 - 1`（`9223372036854775807`） | `freertos_mm/sgl_mm.c` |
| `other` | 无限制 | 无限制 | `other/sgl_mm.c`（使用标准库 `malloc`，无范围检查） |

> 说明：`tlsf` 一行是默认自动推导 `CONFIG_SGL_TLSF_INDEX_MAX` 时的有效范围；手动指定该宏时范围会随索引变化，详见下文 tlsf 小节。

## 各算法详细说明

### lwmem

- 仅 `LWMEM_CFG_FULL = 1`（默认）时检查最小值和最大值；此外始终要求大小大于 0。
- 每个块头 `lwmem_block_t` 由 `next` 指针和 `size_t` 组成，按 `LWMEM_CFG_ALIGN_NUM` 对齐：
  - `SGL_LWMEM_BLOCK_META_SIZE = align_up(2 * sizeof(void *), LWMEM_CFG_ALIGN_NUM)`
  - 32 位为 8 字节，64 位为 16 字节。
- 最小值：对齐后至少需要 2 个最小块（首块 + 结束标记块），并计入起始地址最坏对齐损失 `LWMEM_CFG_ALIGN_NUM - 1` 字节：
  - `min = 2 * meta + (LWMEM_CFG_ALIGN_NUM - 1)`
  - 32 位：`2 * 8 + 3 = 19`；64 位：`2 * 16 + 3 = 35`。
- 最大值：块大小使用 `size_t` 的最高位标记“已分配”，因此块大小必须小于 `2^(sizeof(size_t) * 8 - 1)`：
  - `max = SIZE_MAX >> 1`，即 32 位 `2147483647`、64 位 `9223372036854775807`。
- 若开启 `LWMEM_CFG_ENABLE_STATS`，`lwmem_stats_t` 中统计字段为 `uint32_t`，额外要求 `CONFIG_SGL_HEAP_MEMORY_SIZE <= 0xFFFFFFFF`。

### tlsf

- **默认自动推导模式**（推荐）：`CONFIG_SGL_TLSF_INDEX_MAX` 根据 `CONFIG_SGL_HEAP_MEMORY_SIZE` 自动计算，无需手动配置。
  - 自动推导模式下的合法范围（与总览表一致）：
    - 32 位：`436 ~ 511` 字节，或 `568 ~ 2147486975` 字节；
    - 64 位：`1376 ~ 9223372036854790679` 字节。
  - 例如默认堆 10240 时自动得到 `INDEX_MAX = 14`：32 位允许 `1096 ~ 17467` 字节，64 位允许 `2160 ~ 18519` 字节。
  - 32 位 `512 ~ 567` 在自动推导模式下会触发 `#error`：512 的位宽使自动索引从 9 升到 10，控制结构从 416 字节增到 548 字节，最小需求变成 568 字节，放不下 512~567；该区间手动指定 `CONFIG_SGL_TLSF_INDEX_MAX = 9` 可正常使用（索引 9 的范围是 436~935），只是自动推导不会选它。常规嵌入式堆（≥1KB）不会遇到此问题。
  - 上述上限来自自动索引最大值（32 位 31、64 位 63）；实际还受静态数组大小、`size_t` 和可用 RAM 限制。
- 自动推导规则：
  - `CONFIG_SGL_TLSF_INDEX_MAX = clamp(floor(log2(CONFIG_SGL_HEAP_MEMORY_SIZE)) + 1, 8, 31 或 63)`；
  - 仍可在配置中显式定义 `CONFIG_SGL_TLSF_INDEX_MAX` 覆盖自动值。
- **手动指定 `INDEX_MAX` 时**，每个索引对应一个固定的允许范围（`最小 ~ 最大`）：

  | `INDEX_MAX` | 32 位控制结构 | 32 位允许范围 | 64 位控制结构 | 64 位允许范围 |
  | --- | --- | --- | --- | --- |
  | 8 | 284 | 304 ~ 547 | 560 | 600 ~ 831 |
  | 9 | 416 | 436 ~ 935 | 816 | 856 ~ 1343 |
  | 10 | 548 | 568 ~ 1579 | 1080 | 1120 ~ 2119 |
  | 11 | 680 | 700 ~ 2735 | 1336 | 1376 ~ 3399 |
  | 12 | 812 | 832 ~ 4915 | 1600 | 1640 ~ 5711 |
  | 13 | 944 | 964 ~ 9143 | 1856 | 1896 ~ 10063 |
  | 14 | 1076 | 1096 ~ 17467 | 2120 | 2160 ~ 18519 |
  | 15 | 1208 | 1228 ~ 33983 | 2376 | 2416 ~ 35159 |

- 计算公式：
  - `tlsf.c` 中 `TLSF_64BIT` 未启用，`ALIGN_SIZE_LOG2 = 2`，`SL_INDEX_COUNT_LOG2 = 5`，因此 `FL_INDEX_SHIFT = 7`，`F = FL_INDEX_COUNT = INDEX_MAX - 6`；
  - 控制结构：32 位 `20 + 132 * F` 字节；64 位 `36 + 260 * F + (F 为偶数 ? 4 : 0)` 字节；
  - 最小值：`控制结构 + 5 * sizeof(void *)`（`pool_overhead + block_size_min`）；
  - 最大值：`控制结构 + 2 * sizeof(void *) + (1 << INDEX_MAX) - 1`；
  - 池内最大块必须严格小于 `1 << INDEX_MAX`，等于时会映射到越界的 `fl` 索引导致崩溃，因此最大值中减 1。

### mtlsf

- 最小值：`MEM_MIN_POOL_SIZE = 2048` 字节（`mtlsf_mem_init()` 中显式检查）。
- 最大值：第一级空闲链表位图 `fl_bitmap` 为 32 位，要求 `FL_INDEX_COUNT <= 32`，即：
  - `CONFIG_SGL_HEAP_MEMORY_SIZE < 2^(31 + FL_INDEX_SHIFT)`
  - `FL_INDEX_SHIFT = SL_INDEX_COUNT_LOG2(4) + MEM_ALIGN_SIZE_LOG2`，32 位为 6，64 位为 7；
  - 32 位：`< 2^37`（实际受 `size_t` 限制）；
  - 64 位：`< 2^38`，即最大 `274877906943` 字节。

### umm_malloc

- 块大小 `sizeof(umm_block) = UMM_BLOCK_BODY_SIZE`（默认 8 字节）。
- `umm_multi_init_heap()` 要求块数量满足 `8 <= 块数 <= 32767`，即：
  - `8 <= CONFIG_SGL_HEAP_MEMORY_SIZE / UMM_BLOCK_BODY_SIZE <= 0x7FFF`
  - 默认 8 字节块：最小 `8 * 8 = 64` 字节，最大 `32768 * 8 - 1 = 262143` 字节。

### zephyr_mm

- 需要为 `z_heap` 控制结构、bucket 数组、最小块和堆尾 footer 留出空间，并计入最坏 14 字节的起始/末尾对齐损失。
- 最小值：
  - big heap（8 字节块头、32 位块字段）：70 字节；
  - small heap（4 字节块头、16 位块字段）：58 字节。
- 最大值：
  - 默认（32 位块字段，`bytes / 8 <= 0x7fffffff`）：`(0x7fffffff * 8) + 7 = 17179869183` 字节；
  - 显式定义 `CONFIG_SYS_HEAP_SMALL_ONLY` 时（15 位块数，`bytes / 8 <= 0x7fff`）：`(0x7fff * 8) + 7 = 262143` 字节。
- 平台差异：
  - 64 位平台固定走 big heap（`sizeof(void *) > 4`）；
  - 32 位平台小堆自动走 small heap，大堆自动走 big heap；
  - 显式定义 `CONFIG_SYS_HEAP_SMALL_ONLY` 时所有平台强制走 small heap。

### freertos_mm

- 使用 FreeRTOS-Kernel V11.3.3 的 `portable/MemMang/heap_4.c`（MIT）：单个连续堆上的首次适应 + 相邻空闲块合并算法。
- 上游 `heap_4.c` 默认使用编译期静态数组 `ucHeap[configTOTAL_HEAP_SIZE]`；本适配在 `heap_4.c` 中增加了 `vPortDefineHeapRegion()`，用于接收 SGL 运行时传入的 `mem_start/len`。
- 块头 `BlockLink_t` 由空闲链表指针和 `size_t xBlockSize` 组成，按 `portBYTE_ALIGNMENT = 8` 对齐，`xHeapStructSize` 32 位为 8 字节、64 位为 16 字节。
- `xBlockSize` 最高位用于标记“已分配”，因此块大小必须小于 `2^(sizeof(size_t) * 8 - 1)`。
- 最小值：最坏起始对齐损失 `7` 字节 + 一次最小对齐请求（32 位 `16` 字节、64 位 `24` 字节）+ 末尾结束标记块 `xHeapStructSize`（32 位 `8` 字节、64 位 `16` 字节），即 32 位 `31` 字节、64 位 `47` 字节。
- 最大值：`SIZE_MAX >> 1`，即 32 位 `2147483647` 字节、64 位 `9223372036854775807` 字节。
- `heap_4` 只管理单个连续堆区域，`sgl_mm_add_pool()` 不支持（会记录错误并触发断言）。
- 适配层使用本地最小兼容头 `FreeRTOS.h` / `task.h`，将调度器挂起/恢复和临界区处理为空操作，适用于 SGL 单线程界面循环场景。

### other

- 使用标准库 `malloc/free/realloc`，不依赖传入的 `mem_start/len`，因此对 `CONFIG_SGL_HEAP_MEMORY_SIZE` 没有范围要求，未添加 `#error` 检查。
- `mem_start/len` 仅用于累加 monitor 的 `total_size`。
