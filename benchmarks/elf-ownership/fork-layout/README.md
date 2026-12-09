# Fork cost by namespace and page contents

The same static arm64 program tested 16 MiB of writable memory in either a zero-initialized executable data segment or a private anonymous mapping. It wrote one 64-bit word per 4 KiB page. One configuration wrote the same value to every page. The other assigned a distinct value to each page. Each VM ran six forks and changed the values before alternate forks. The child waited on a pipe until the parent had timestamped its return from fork, then verified and overwrote one page in 32. After each child exited, the parent checked all 4,096 pages against its original values. File setup, page preparation and parent verification are outside the reported fork and lifecycle times. [Probe](layout.c)

Four fresh one-vCPU, 4 GiB VMs ran each combination on Kykeon and Apple. The program ran either directly or after creating a user/PID namespace. Across 384 verified forks, the table shows median milliseconds through return to the parent. Each cell contains 24 observations. [Individual forks, including time through child exit](forks.csv)

| Platform and namespace | Executable data, identical | Executable data, distinct | Anonymous, identical | Anonymous, distinct |
|---|---:|---:|---:|---:|
| Kykeon, initial | 0.059 | 0.060 | 0.058 | 0.058 |
| Kykeon, nested | 0.855 | 1.394 | 0.872 | 1.463 |
| Apple, initial | 0.068 | 0.069 | 0.069 | 0.069 |
| Apple, nested | 0.068 | 0.067 | 0.067 | 0.070 |

Two more Kykeon VMs per configuration counted native snapshot operations. All 96 diagnostic forks passed. The directly launched probes never entered the immutable snapshot interning function. In the nested namespace, six forks with identical anonymous pages created 38 new records in each VM, including unrelated process pages. With distinct pages the same test created 24,608 records in each VM. Executable data gave the same counts. Each child was reaped before creating the next, so this count includes frames recreated over time. The separation explains why the fast parent-return measurements in the initial namespace do not characterize Chromium's snapshot work. [Diagnostic counts](fork-counts.csv)

## Changing Chromium's parent working set

A preload library intercepted libc fork only in the Chromium executable. The first time a given parent process called fork, the library reserved 16 MiB of private anonymous memory or reused the reservation it had inherited. In the dirty mode it wrote one distinct word per page incorporating the parent's PID. It timed preparation separately, then timed fork until return in the parent. Both modes retained the mapping through process exit. The browser still launched normally, rendered the JavaScript calculator and returned 42. [Instrumentation](chromium.c)

Eight fresh VMs per mode and platform ran the headless benchmark in shuffled orders. Each of the 32 launches recorded three preparing parents and five completed parent-side libc fork intervals. The intervals cover only the calls observed by the wrapper and may include child execution before the parent resumes. The Apple browser timer began after the ordinary file preload. [All measurements](browser.csv)

| Platform, mode | Sum of preparation intervals (ms) | Sum of observed forks (ms) | Whole browser launch (ms) |
|---|---:|---:|---:|
| Kykeon, reserve | 0.11 | 40.93 | 362.05 |
| Kykeon, dirty | 3.33 | 44.00 | 369.80 |
| Apple, reserve | 0.01 | 1.80 | 322.39 |
| Apple, dirty | 10.71 | 5.91 | 336.75 |

Dirtying the pages raised the sum of fork intervals in all eight matched pairs on each platform. The median paired increase was 3.02 ms on Kykeon and 4.49 ms on Apple. One dirty Kykeon launch took 1,154.7 ms and is included. The median paired increase in whole-launch time was 7.8 ms on Kykeon. The extra pages did not explain the roughly 39 ms platform difference already present in the reserve condition's observed fork intervals.

Four additional Kykeon VMs per mode counted operations over a complete command, including fork paths outside the wrapper. With the extra pages dirty, median new snapshots rose from 25,872 to 54,543. The difference represents about 112 MiB of cumulative 4 KiB copies across the launch. The median count of successful full-page equality comparisons remained about 61,079 in both modes. This measurement separates additional copies from the time to write the original pages. [In-browser counters](browser-counts.csv)

## Timing inside libc fork

A separate preload library registered a prepare handler and a parent handler with pthread_atfork during Chromium initialization. It reserved no extra pages. Eight more VMs per platform verified the calculator and recorded five parent-return intervals apiece. Summed across those calls, median time from the prepare handler to the parent handler was 36.81 ms on Kykeon and 1.16 ms on Apple. The portion outside both handlers totaled less than 0.011 ms in every VM. The larger interval includes libc's internal fork work, the kernel and any child or other task that runs before the parent resumes. These timestamps locate the gap but cannot assign it entirely to kernel CPU. [Probe](fork-window.c) and [all four timestamps per call](windows.csv)

## Allocating snapshot records in groups

The control allocates one native metadata record for each new immutable page and maintains a 512-pointer reverse index per 2 MiB slab. The experimental kernel uses eight group pointers per slab. It allocates 64 records at a time and frees the group after its last occupied slot is released. A child still acquires its own hold before using a page and the shared page contents remain unchanged for the lifetime of its holds. This differs from the earlier full-slab inline allocation in the granularity at which a partially used slab can release metadata. [Kernel change](groups.patch) and [earlier full-slab experiment](../../display-memory.md#fork-snapshot-metadata-and-timer-arithmetic)

The candidate passed runtime, wait, static and PIE executable tests. An additional probe held four child snapshots concurrently, with a different quarter of the parent's pages modified between forks. It rotated the order of child exits over five rounds and checked all 2,113 page signatures in each child and in the parent after each reap. Two VMs per platform or kernel verified all 120 child snapshots. [Sibling lifetime probe](sibling-holds.c) and [results](siblings.csv)

In 192 gated forks using the ownership kernels in nested namespaces, distinct pages took a median of 1.401 ms through parent return on control and 1.272 ms on the grouped build. Total time through child exit changed from 1.649 to 1.489 ms. With identical pages, parent-return time changed from 0.840 to 0.851 ms. These medians pool the executable and anonymous cases. [Gated fork measurements](group-forks.csv)

An instrumented grouped kernel verified the allocation mechanism in eight more Chromium runs. In the reserve condition, 25,872 snapshot records needed only 402 native allocations of record storage. With the dirty working set, 54,543 records needed 850 allocations. Each record was 48 bytes. In the reserve case the greatest simultaneous group capacity was 522 KiB. The greatest simultaneous live record count was 11,081 (519.4 KiB of records). These peaks cover metadata only. All groups and pages were released by guest command exit in every run. Record allocation counts exclude the 4 KiB page contents and other structures such as slab descriptors. [Allocation and release counters](metadata.csv)

Six fresh timing rounds and six separate footprint rounds rotated all six orders across control, grouped metadata and preloaded Apple. All 72 launches verified the calculated DOM or digits in the visible frame. The grouped kernel improved headless startup in four of six timing pairs. The grouped kernel reached the frame sooner in three pairs and later in three. [Fresh browser results](group-fresh.csv)

| Configuration | Headless (ms) | Visible frame (ms) | Headless peak (MiB) | Frame peak (MiB) |
|---|---:|---:|---:|---:|
| Kykeon control | 351.15 | 327.26 | 550.01 | 590.07 |
| Kykeon grouped metadata | 348.40 | 338.76 | 549.92 | 587.10 |
| Apple | 337.07 | 327.95 | 961.36 | 990.10 |

Three additional VMs per configuration ran 16 fresh-profile headless browsers each. The table reports medians of per-VM warm means over launches 2–16, and the median VM lifetime peak at launch 16. The two Kykeon builds used the same ownership, allocator, reclamation and timer settings and the same aligned root archive. All 144 launches passed. [Per-launch measurements](group-repeated.csv)

| Configuration | Warm launch (ms) | Peak at launch 16 (MiB) |
|---|---:|---:|
| Kykeon control | 313.49 | 748.52 |
| Kykeon grouped metadata | 312.33 | 753.91 |
| Apple | 215.87 | 704.28 |

Two VMs per configuration then ran 64 sequential fresh-profile Chromium processes, reversing the configuration order in the second round. All 384 launches passed. The per-VM means below cover launches 2–64. Grouping records improved the isolated unique-page fork benchmark, but browser latency and peak memory both changed direction across the two sustained pairs. [Sustained measurements](group-sustained.csv)

| Configuration | Warm launch by VM (ms) | Lifetime peak by VM (MiB) |
|---|---:|---:|
| Kykeon control | 324.61 / 327.40 | 930.05 / 936.17 |
| Kykeon grouped metadata | 325.29 / 325.19 | 964.60 / 931.27 |
| Apple | 206.87 / 207.89 | 781.92 / 781.55 |

### When the child and parent resume

Eight paired headless Chromium launches produced five matched libc fork calls each. The child reached its at-fork callback before the parent on 40 of 40 Kykeon forks and 4 of 40 Apple container forks. For each launch we summed each interval across its five forks, then took the median across launches. All 16 launches passed the browser check. [Probe source](fork-child-window.c) · [Paired timestamps](child-windows.csv)

| Median summed interval per launch (ms) | Kykeon | Apple container |
|---|---:|---:|
| Prepare callback to first callback in either process | 17.37 | 0.82 |
| Additional parent wait after the child reached its callback | 19.13 | 0.02 |
| Prepare callback to parent callback | 36.50 | 0.84 |

The child recorded its timestamp before writing the trace line. That write can affect when the parent resumes. These wall-clock intervals include scheduling and runtime work and cannot assign CPU time to either process.

### Changing the first scheduling turn

Each of eight rounds ran all five first-turn budgets in randomized order. All 40 fresh VMs produced the expected DOM. The before-first-callback interval was stable across budgets. Most of the change in the parent's fork time came after the child reached its callback. Letting the parent resume earlier did little for total launch time in this workload. [Per-fork timestamps](budget-windows.csv) and [instrumented launch times](budget-launch.csv)

| First turn (traps) | Prepare to first callback (ms) | Additional parent wait (ms) | Child first (out of 40) | Verified launch (ms) |
|---:|---:|---:|---:|---:|
| 32 | 17.36 | 0.46 | 28 | 360.65 |
| 128 | 17.39 | 5.80 | 40 | 355.30 |
| 640 (default) | 17.42 | 19.17 | 40 | 356.00 |
| 1,280 | 17.50 | 37.37 | 40 | 357.60 |
| 2,560 | 17.44 | 38.90 | 40 | 353.25 |

### Short first turns for process leaders

An experimental kernel gave an immediately runnable process leader 32 traps and an additional thread 1,280 traps on its first turn. The kernel identifies a leader by comparing thread ID and process ID at spawn. Queued starts and later turns retained the 640-trap budget. The patch targets the generated runtime and its typed kernel adapter. [Experimental patch](leader-turn.patch)

Three VMs per configuration each ran 16 fresh-profile browsers without the fork probe. All 144 launches calculated the expected DOM and exited successfully. The table reports medians across VMs. Time and instruction counts are per-VM means over launches 2–16. Peak memory is the host VM process lifetime peak through launch 16. The split budget reduced warm time by about 2 ms, while its median peak rose by 21 MiB. The split-budget kernel ran faster in two of the three rounds and used less peak memory in one. [Per-launch timings, host counters and footprint](leader-repeated.csv)

| Configuration | Warm launch (ms) | Instructions (billions) | Peak at launch 16 (MiB) |
|---|---:|---:|---:|
| Kykeon control | 314.90 | 3.421 | 752.24 |
| Kykeon split budget | 312.75 | 3.410 | 773.69 |
| Apple container | 213.99 | 1.767 | 704.05 |

Fresh single-launch measurements rotated all six configuration orders in six timing rounds and six separate footprint rounds. All 72 launches verified either the calculator DOM or its visible digits. The split budget saved about 21 MiB at the visible frame, but its paired median time to that frame increased by 34.66 ms. The release prototype also passed the guest runtime, wait/exit, static exec and PIE exec checks. [Fresh measurements](leader-fresh.csv)

| Configuration | Headless (ms) | Visible frame (ms) | Headless peak (MiB) | Frame peak (MiB) |
|---|---:|---:|---:|---:|
| Kykeon control | 351.15 | 352.05 | 550.61 | 608.22 |
| Kykeon split budget | 351.45 | 359.11 | 550.09 | 587.08 |
| Apple container | 332.25 | 333.21 | 961.58 | 990.66 |

The allocator also revalidates its list of free ranges during memory operations. A separate experiment counted repeat validations and tested a weak reference to the preceding cut result. [Allocator range validation](ordered-ranges/README.md)
