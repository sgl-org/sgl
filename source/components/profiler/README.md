# SGL 轻量级性能分析器

默认关闭。CMake 工程加 `-DSGL_PROFILER=ON`。手动移植时在统一的配置头设置 `CONFIG_SGL_PROFILER 1` 并加入本目录的 `sgl_profiler.c`，重新编译内核和驱动。无需改控件，无需串口或操作系统。

## 采一段 30 FPS 动画

给出单调递增的 32 位微秒时间函数 `board_micros`。在 `sgl_init()` 成功后、首帧之前开始，也可以等所有传输完成后开始。下列片段在 GUI 线程的两个不同位置调用。

```c
#if CONFIG_SGL_PROFILER
/* Begin a window once. Retry between tasks if the previous transfer is pending. */
bool started = sgl_profiler_start(board_micros, 33333u);
#endif
```

```c
#if CONFIG_SGL_PROFILER
/* Read between task iterations, for example once per second. */
sgl_profiler_stats_t s;
if (sgl_profiler_read(&s)) {
    uint32_t fps_x10 = sgl_profiler_fps_x10(&s);
    uint32_t mean_draw_us = s.submitted_frames ? s.draw_us / s.submitted_frames : 0;
    /* Save the snapshot or send it from a low-priority task. */
    (void)fps_x10;
    (void)mean_draw_us;
}
#endif
```

读数从上次成功启动开始累计。再次调用 start 清零并重启，传入 `NULL, 0` 停止并清零。有已跟踪的传输未完成时启动或停止返回 false，保留原窗口。不要在绘制回调或中断里读快照。单次时钟回绕可正常计时，窗口应在任一 32 位计数器溢出前结束。建议每次测 1 到 10 秒，分段保存。不要在采样路径内打印。

## 指标怎么读

| 字段 | 口径 |
|---|---|
| elapsed_us / submitted_frames / completed_frames | 经过时间、提交帧数、最后一块已完成的帧数。一次有绘制的任务循环计一帧，空闲不计。完成帧率包含空闲时间，不能当作面板 VSYNC。 |
| dirty_areas / pixels | 分块前接受的脏矩形个数、实际提交的像素总数。重复覆盖和坐标对齐都计入。 |
| flushes / completed_flushes | 已提交和已完成的分块数。未完成的耗时暂不计入。 |
| draw_us / wait_us | 分块绘制累计耗时、等可用帧缓冲的累计耗时。绘制包括控件回调与其中的解码，不能直接分摊到单个函数。 |
| flush_us | 提交前到驱动调用 `sgl_fbdev_flush_ready()` 的累计时间，含颜色转换、旋转及排队。异步时与其他分块绘制或等待重叠，不能把三项相加当作帧耗时。 |
| max_frame_us / over_budget | 从第一块脏区被接受到末块完成的最长帧耗时及超预算次数。开始前的事件、脏区收集和首次 TE 等待不计入。预算为零时不计超时。 |
| heap_used / heap_peak | SGL 堆当前和窗口峰值，单位 B。默认 lwmem 在 malloc、realloc 返回后采样，也包含分配器开销。不含栈、静态缓冲、外部堆或 realloc 内部瞬时占用。其他分配器只在启动与读取时采样，可在分配后调用 `sgl_profiler_heap_sample(used_bytes)`。 |
| objects | 快照时活动屏幕及其子孙对象数，含隐藏项，不含其他缓存页。只在读取时遍历。 |

## 驱动要求

沿用 SGL 单缓冲或双缓冲的顺序完成约定，每次提交只在真正完成时调用一次 `sgl_fbdev_flush_ready()`。提前确认只能测到入队时间。假定单个 GUI 执行上下文及同核中断，32 位对齐读写不可分割。时钟必须在完成中断中也能无阻塞读取。多核并发驱动应由移植层同步或将完成通知串行化。切换窗口前排空未跟踪的旧传输。

## 复测

```sh
cmake -S tests/profiler -B build/profile -DCMAKE_BUILD_TYPE=Release
cmake --build build/profile
ctest --test-dir build/profile --output-on-failure
build/profile/benchmark active
cmake -S tests/profiler -B build/off -DSGL_PROFILER=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build/off
build/off/benchmark
```

基准使用默认 RGB565、song23 和 lwmem。每项 3000 次，依次改变数字、更新 32 点折线、重绘 RGB565、刷新 16×16 脏区、解码 48×48 QOI。输出列依次为场景、总墙钟微秒、像素、最终画面校验值。active 模式追加绘制微秒、刷屏微秒、堆峰值和分块数。对比时保持编译优化、时钟、屏幕和缓冲一致。极短操作受计时精度影响，优先看多轮累计值。
