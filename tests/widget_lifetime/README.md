# Widget lifetime regression

Build from the repository root with the default lwmem allocator.

```sh
cmake -S tests/widget_lifetime -B build-life -DCMAKE_BUILD_TYPE=Release
cmake --build build-life --config Release
ctest --test-dir build-life -C Release --output-on-failure
```

Each widget runs in a fresh process with a resident home page, one temporary page, a one-entry history and no page cache. Each of 10,000 iterations pushes the temporary page, returns home, then calls `sgl_page_manager_tick(&manager, 0)` after event processing. The test checks the active root, page count, creation/destruction counts and free heap against the original home state on **every** return. A separate case exercises queued object events, active key groups, concurrent object actions and a caller-owned animation.

Run an individual test with `build-life/lifetime linechart 10000` (adjust the executable path for multi-configuration generators). The output fields are:

```text
widget,created,destroyed,free_start,first_loaded_bytes,first_retained,final_retained,drift_cycles
```

All sizes are in bytes. Loaded bytes include the temporary root and any live resources at the sample point. They do not measure peak working memory. Retained bytes are the differences in free heap after returning home.

The test enables QR codes and the page manager. It includes the filesystem, slate and Bézier translation units needed by the complete set of factories. Menu and ViewList render a first frame to exercise deferred allocations. Other cases cover construction, selected setup operations and destruction, including switching formatted labels to borrowed buffers, resizing chart descriptors with caller-owned data and leaving during a switch animation. Media and file widgets do not require external assets or a mounted device. This is a lifecycle regression, not a playback, input hardware or pixel-accuracy test.

To compare a leaking revision without exhausting the default heap, copy this test directory to that revision. In **both** disposable host trees set `SGL_HEAP_MEMORY_SIZE` to 8388608 in the root CMake configuration before building. Leave production defaults unchanged. For the original revision, run only the individual widget cases when collecting allocation deltas.
