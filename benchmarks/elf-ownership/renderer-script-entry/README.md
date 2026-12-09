# Waiting for the calculator renderer to enter its script

The X11 calculator recorded a Chromium user timing mark at the first instruction of its inline script. Navigation ID and frame ID associated that mark with the calculator navigation. The page's Navigation Timing responseEnd value distinguished it from other documents in the same frame. The frame observer still required the rendered digits. Chromium used a 2 MiB trace buffer and wrote the trace after pixel verification. Timing probes can change the scheduling pattern, so candidate comparisons below use the ordinary untraced workloads.

## Where the time went

Eight traces on the shipping release gave a median 80.3 ms from response end to script entry. The calculator renderer’s initialization overlapped 22.8 ms of that interval. A separate eight-run CPU-accounting series on an earlier diagnostic kernel showed simultaneous work by the browser, Chromium services and the address-bar renderer. That series used complete 5 ms bins within each interval and covered only part of the coldest launch. [Timestamp and CPU observations](intervals.csv) and [per-thread samples](owners.csv)

An instrumented build of the current kernel recorded the beginning and end of explicit scheduler yields and pending syscalls. It recorded waits of at least 20 µs. The three longest intervals were 342.9, 339.0 and 234.8 ms. The calculator renderer's main thread spent 298.7, 283.4 and 216.9 ms respectively waiting to resume after yielding. Those totals accumulated across 24, 16 and 20 yields. The longest individual delays were 34.2, 65.9 and 27.7 ms respectively. In two other launches it spent 140.3 of 145.0 ms and 46.3 of 49.8 ms in pending futex calls. A pending interval includes time from blocking until the guest runs the continuation. [Current-kernel waits](waits.csv) and [individual overlapping waits](wait-calls.csv)

A second current-kernel diagnostic recorded guest userspace execution along with the waits in each of eight fresh VMs. Across trials the median interval was 124.0 ms and complete bins covered 117.5 ms. The median times in those bins were 7.3 ms for the calculator main thread, 19.0 ms for the browser process, 3.6 ms for the address-bar renderer, and 72.5 ms outside guest userspace. The latter includes the guest runtime, the hypervisor and time the host did not schedule the VM. Medians of individual components need not add up to the median total. [Joint accounting by process and wait type](joined.csv) and [instrumentation](interval-cpu.patch)

A third eight-VM series measured syscall dispatch as well as guest userspace execution. The median response-to-script interval was 81.6 ms. Complete bins covered 77.5 ms, with medians of 6.2 ms in calculator-main userspace, 16.8 ms in browser-process userspace, 32.8 ms in synchronous syscall dispatch and 15.9 ms outside dispatch and userspace. Within dispatch, recvmsg accounted for a median 7.0 ms, epoll_pwait 3.0 ms and writev 2.7 ms. Each observation uses guest elapsed time. Host descheduling during a handler can increase its measured cost. [Dispatch breakdown](dispatch-joined.csv) and [per-syscall costs](dispatch-calls.csv)

## Disposable shader caches on the visible workload

Both platforms ran the same Xvfb, browser command, new profile and pixel verifier. The only browser-argument change was disabling the GPU shader disk cache. Each batch used all 24 permutations of platform and setting. The first batch observed host VM footprint throughout every launch. The repeat measured timing in its first 16 rounds and footprint in the remaining eight.

| Kykeon visible launch | Default cache | Disk caching disabled |
|---|---:|---:|
| Initial median frame time | 429.8 ms | 401.3 ms |
| Repeat median frame time | 403.1 ms | 460.0 ms |
| Initial median peak footprint | 642.1 MiB | 621.3 MiB |
| Repeat median peak footprint | 621.5 MiB | 618.2 MiB |

A separate guest-side inventory walked the profile immediately after pixel verification. It counted regular files under GPUCache, shader-cache and Dawn directories. Across four inventories per platform and setting, the default produced 18 cache files totaling 1,688,760 bytes, and disabling the cache produced three zero-byte files on both platforms. The timing benefit did not reproduce. [Initial runs](shader.csv), [repeat](shader-repeat.csv) and [post-frame file counts](cache-files.csv)

## Short vector I/O

One verified Soma variant decoded arrays of up to two I/O vectors directly, preserving the original guest-field read order. Another specialized a single-vector nonblocking stream write. It retained the capacity check, short-write behavior, zero-length notification and error returns. Both passed Soma verification and extraction and the offline runtime suite. The single-vector write took 512.6 ms to the first frame compared with 584.4 ms for release in eight rounds. Headless medians were 424.4 and 426.5 ms. Across three VMs per setting, repeated headless launches did not show a consistent instruction or peak-memory improvement for either variant. [Decoder patch](short-iovec.patch), [write patch](one-writev.patch), [fresh runs](vectors-fresh.csv) and [repeated launches](vectors-persistent.csv)

## Scheduler changes

One candidate extended the first turn after a pending syscall completed from 250 to 500 µs. Another did so only for futex wakeups. The trap-count limit stayed at 640. In the first eight fresh rounds, extending the turn for all wakeups reduced median first-frame time from 493.2 to 382.1 ms. In an independent 16-round run that difference shrank to 5.5 ms. The same change raised median headless launch time by 4.4 ms in the repeat. [Initial comparison](turns-fresh.csv), [repeat](futex-fresh.csv) and [wake-up patch](io-wakeup.patch)

| Fresh VM, 16 rounds | Headless DOM (ms) | Verified frame (ms) | Headless peak (MiB) | Frame peak (MiB) |
|---|---:|---:|---:|---:|
| Kykeon release | 407.0 | 413.8 | 568.2 | 631.0 |
| Longer turn after any wakeup | 411.4 | 408.3 | 568.2 | 630.6 |
| Longer turn after futex wakeup | 410.6 | 428.4 | 567.6 | 639.6 |
| Preloaded Apple container | 352.8 | 340.6 | 961.8 | 990.5 |

Two VMs per configuration then ran 64 headless launches each. The table gives separate VM results. Time and retired instructions are means over launches 2–64. Memory is the lifetime peak through launch 64. The repeated-launch Kykeon baseline includes the experimental ELF ownership work. It differs from the shipping guest used for the fresh comparison. [All 512 launches](futex-long.csv)

| Configuration | Launch time (ms) | Retired instructions (billions) | Final peak (MiB) |
|---|---:|---:|---:|
| Kykeon baseline | 440.2 / 400.1 | 3.885 / 3.882 | 989.5 / 992.4 |
| Longer turn after any wakeup | 382.6 / 397.8 | 3.832 / 3.846 | 974.4 / 1014.1 |
| Longer turn after futex wakeup | 416.1 / 394.6 | 3.838 / 3.839 | 987.2 / 997.9 |
| Apple container | 235.3 / 236.1 | 1.781 / 1.785 | 781.3 / 782.1 |

A separate change temporarily shortened turns after a thread experienced a long wait in the runnable queue. Across six fresh rounds, median time to a verified frame rose from 428.7 to 447.8 ms and median headless launch time rose from 431.1 to 440.0 ms. [Queue-delay patch](queue-delay.patch), [fresh results](queue-delay-results.csv) and [16-launch runs](queue-delay-front-cpu.csv)

## Receiving Unix socket messages

The packet-receive experiment repeated the [earlier empty-control optimization](../README.md#receiving-messages-without-ancillary-data) on the same workloads as the scheduling comparisons. The kernel skipped ancillary-data processing when a packet carried no descriptors and needed no credentials or truncation report. Six fresh rounds gave a median headless time of 418.6 ms versus 416.8 ms on release and a verified frame time of 523.7 ms versus 507.4 ms. Both fresh peak footprints were slightly higher on the candidate. In the per-candidate CSV files, `aligned` identifies the candidate under test. [Patch](plain-recv.patch), [fresh runs](plain-recv-results.csv) and [repeated launches](plain-recv-front-cpu.csv)

In eight additional traced launches, the eight response-to-script intervals totaled 1,451.4 ms. Across guest threads, 12,871 recvmsg calls returned EAGAIN and used 44.0 ms of handler wall time inside the intervals. Another 6,460 returned payloads and used 33.6 ms. The initial dispatch of 122 calls that became pending used 0.4 ms. Thus the packet fast path applied to a smaller share of the measured receive cost than empty probes. [Receive outcomes by launch](recv-outcomes.csv) and [probe](recv-timing.patch)

The [named Unix socket experiments](named-sockets/README.md) identify the handler used by the empty probes and compare the cost of handling them directly.
