# 页面管理组件

本组件为多页面应用提供定长返回栈、按需建页和延迟回收。默认关闭，不注册全局管理器或定时器。原有 `sgl_screen_load()` 接口和主循环保持不变。

## 运行三页示例

CMake 配置时传入 `-DSGL_PAGE_MANAGER=ON`，将 [page_manager.c](../../../examples/page_manager/page_manager.c) 加入应用。手动构建时将 `CONFIG_SGL_PAGE_MANAGER` 设为 1，并编译本目录的 `sgl_page_manager.c`。接口见 [sgl_page_manager.h](../../include/sgl_page_manager.h)。

初始化 SGL 并设置系统字体后调用一次 `sgl_page_manager_example()`。在每次 `sgl_task_handler()` 处理完输入后调用 `sgl_page_manager_example_poll()`。依次点击 Setup、Review、Back、Home，可以观察到返回时复用设置页。首页常驻，最多缓存一个已离开的非常驻页。

## 创建自己的管理器

- 零初始化 `sgl_page_manager_t`，准备只读配置和 `uint8_t storage[SGL_PM_STORAGE(页数, 历史深度)]`。配置、标志表、上下文和工作区须一直有效。每个实例独占工作区，管理器自身不申请堆。
- `count` 为 1 到 254，页号从 0 开始。`startup` 指定启动页。`flags` 可为空，默认按需创建。设置 `SGL_PM_KEEP` 的页面会在初始化时创建，直到关闭才释放。
- `show` 切换页面并保留历史。`push` 记录来源页，满栈时丢弃最早记录。`history` 为 0 时不记录。`back` 弹出一条历史，空栈时回到启动页。`home` 返回启动页并清空历史。历史只存页号，目标已释放时会重新创建。
- 在同一 GUI 线程中调用。生命周期回调内重复导航会得到 `SGL_PM_BUSY`。如需继续导航，在回调返回后处理请求。

## 生命周期与内存

1. 若目标尚未创建，可选的 `can_create(ctx, id)` 先检查建页预算。返回 false 时本次导航失败。应用可结合目标页峰值和 `sgl_mm_get_monitor().free_size` 做预检。总空闲量不能保证存在足够大的连续块。
2. `SGL_PM_CREATE` 创建未激活的页面。失败时由回调清理半成品并返回 false。管理器保留原页和历史，返回 `SGL_PM_CREATE_FAILED`。需要为新旧页面同时存在预留空间。
3. 准备成功后依次触发旧页 LEAVE、目标页 LOAD 和 ENTER。LOAD 应同步调用 `sgl_screen_load()`。只有 CREATE 的返回值影响导航。
4. 输入分发结束且旧页引用已释放后调用 `sgl_page_manager_tick(&manager, elapsed_ms)`。如果使用异步转场，等转场完成后再回收。传 0 只回收。否则回收后给当前页和已加载的 `SGL_PM_BACKGROUND` 页面发送 TICK。常驻与后台计时可以独立设置。
5. `cache` 限制非活动、非常驻页的保留数量。超额时优先淘汰最久未访问的页面。可选的 `low_memory(ctx)` 在安全回收点检查内存压力，每淘汰一页后重新检查，直到压力解除或没有可淘汰页。两个检查回调均应只读。建页失败后可在安全点调用 `sgl_page_manager_trim()` 清空缓存再重试。
6. DESTROY 中先解除动画、焦点和外部引用，再删除页面并清空句柄。关闭前先切换到管理器以外的有效屏幕，再调用 `sgl_page_manager_close()`。不要将空指针或当前活动页传给 `sgl_obj_delete()` 来释放整页。

## 主机测试

在仓库根目录运行，使用默认字体和内存配置。测试通过模拟输入和同步刷屏回调执行，无需实际 LCD。

```sh
cmake -S tests/page_manager -B build-pm
cmake --build build-pm --config Release
ctest --test-dir build-pm -C Release --output-on-failure
```
