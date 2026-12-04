# Epoll watch liveness during Chromium startup

The experiment changes how the generated epoll provider drops dead watches. Control calls the existing predicate. Direct uses the reference count in the filtering loop. Scan first checks whether all watches are live, and only invokes the original filter if one has died. The three guests differ by one mode word. The specialization assumes the predicate currently supplied by the sole caller. The [prototype](filter.patch) is benchmark-only. A [100-round check](watch.c) verified duplicate descriptor lifetime, final close and descriptor reuse on all three guests and Apple.

Six fresh VMs per cell ran in balanced order with 4 GiB and one vCPU. Apple preloaded the Chromium files before timing. Headless time ends at the JavaScript DOM result. Headful time ends at the benchmark frame. Memory is the peak physical footprint of the host VM process across its lifetime, including preload. Values are medians. [Fresh measurements](fresh.csv).

| Workload | Control | Scan | Apple Container |
|---|---:|---:|---:|
| Headless, ms | 355.4 | 354.1 | 316.3 |
| Headless, MiB | 567.8 | 568.2 | 961.7 |
| Headful, ms | 507.0 | 435.1 | 336.4 |
| Headful, MiB | 643.3 | 618.9 | 991.1 |

In two 16-launch persistent VMs per mode, scan averaged 339 and 338 ms over launches 2–16, control 343 and 366 ms, and Apple 213 and 212 ms. Scan peaked at 1,029 and 1,025 MiB, control at 1,021 and 1,019 MiB, and Apple at about 705 MiB. A separate hardware-counter batch showed overlapping instruction counts among the three guests. The fresh headful improvement merits replication given the timing spread and small sample. The scan did little for fresh headless startup or persistent memory use. [Persistent launches](persistent.csv) and [hardware counters](cpu.csv).
