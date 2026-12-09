# Chromium shared-memory startup costs

Kykeon's browser syscall policy accepts only the close-on-exec bit for memfd_create. A warm Chromium launch asked for close-on-exec and sealing support 69 times with result EINVAL in each of two traced Kykeon VMs. In both launches Chromium opened 69 distinct temporary names under /dev/shm, with 89 opens and 69 unlinks. The two Linux traces had zero such opens and 63 requests to seal memory descriptors against growing, shrinking and further sealing per warm launch. These are functional restrictions Chromium requests from the kernel. [Guest policy](../../../../../soma/browser_syscall.soma) and [original syscall census](../README.md)

## Forcing the file fallback on Apple

An arm64 wrapper installed a Linux syscall filter before running the same Chromium driver. Both arms enabled no-new-privileges and executed the same filter instructions. One arm permitted memfd flags. The other returned EINVAL for bits beyond close-on-exec. Each wrapper checked the results for flags 1, 3 and 11 before exec. In two separate traced VMs, permitting the flags produced 63 seal requests and zero opens of Chromium temporary files in /dev/shm. Restricting them produced zero seal requests and 85 opens across 65 temporary names. [Filter source](filter.c)

Four order-balanced pairs of fresh one-vCPU, 4 GiB Apple VMs each ran 16 fresh-profile calculator launches without tracing. All 128 launches verified the DOM and Chromium exit. The table reports medians of four VM means over launches 2–16, and median VM lifetime peak at launch 16. [Individual launches and host counters](apple-browser.csv)

| Apple policy | Warm elapsed (ms) | Retired instructions (billions) | Peak (MiB) |
|---|---:|---:|---:|
| Permit | 212.29 | 1.7664 | 706.22 |
| Restrict | 213.22 | 1.7737 | 706.31 |

The restriction slowed all four paired VM means, by 0.73–1.65 ms. Peak footprint rose in two pairs and fell in two.

## Isolated region cost on Kykeon

The same static arm64 executable created a 4 KiB region, wrote through one shared mapping, verified the byte through a second mapping, unmapped both and closed the descriptor. It alternated anonymous close-on-exec descriptors with exclusively created and unlinked /dev/shm files. Four VMs per platform ran four rounds of 128 regions per mode. Kykeon used the control release image. The probe measures the guest's existing anonymous-file mechanism with flag 1. Chromium's additional sealing, size variation, descriptor transfers and occasional second open are outside this loop. [Probe](allocate.c) and [all round timings](region-cost.csv)

| Median per region (µs) | Anonymous | Named | Paired extra cost |
|---|---:|---:|---:|
| Kykeon | 29.36 | 39.55 | 8.37 |
| Apple | 3.57 | 4.79 | 1.16 |

At 69 regions the measured Kykeon naming overhead projects to 0.58 ms per launch. Even the anonymous operation took substantially longer on Kykeon. A first version of this probe checked visibility through pread and exited unsuccessfully on Kykeon. The reported rounds specifically verify visibility between two shared mappings.

## Where the time goes

A second arm64 probe timed nine steps in a region's lifetime with the architectural counter. Each VM ran three rotated rounds of eight regions per size and access pattern. Each region began as a new zero-length anonymous file. The sparse case checked and wrote one byte on the first page, then checked it through the read-only alias. The dense case did so on every page. The table shows medians over 12 round means from four VMs per platform. Times include the counter reads. [Probe](stages.c) and [rounds in microseconds per region](stage-cost.csv)

| Stage at 1 MiB | Kykeon, first page (µs) | Apple, first page (µs) | Kykeon, all pages (µs) | Apple, all pages (µs) |
|---|---:|---:|---:|---:|
| Extend file | 134.16 | 0.19 | 130.13 | 0.21 |
| Create first mapping | 98.56 | 0.36 | 96.83 | 0.38 |
| Check zero and write | 0.04 | 1.08 | 1.06 | 219.84 |
| Create read-only alias | 1.53 | 0.36 | 1.48 | 0.44 |
| Check alias contents | 1.02 | 0.31 | 141.94 | 12.50 |
| Unmap alias | 5.67 | 0.59 | 5.62 | 8.81 |
| Unmap first mapping | 3.07 | 0.98 | 2.92 | 23.69 |

Kykeon paid most of the sparse case's cost before the first application access. For dense access its first mapping made writes cheap, while reading all pages through a second mapping incurred a separate cost. Both traced Kykeon browser launches made 127 successful ftruncate calls, 35 of them to length zero. Requested lengths totaled 7.25 MiB per launch, including 24 requests for 128 KiB and 11 for 256 KiB. On Apple the warm traces recorded 201 mmap entries with MAP_SHARED per launch, including 51 at 128 KiB and 25 at 256 KiB. Those counts cover all files. The Kykeon syscall logger records the first three mmap arguments and omits the flags needed to classify its mmap calls. [Counts by requested size](browser-region-sizes.csv)

## Removing duplicate zeroing on initial growth

The VFS normally allocates a zero-filled byte buffer, copies the old logical contents and clears the newly exposed range. An experimental Soma branch for positive growth from zero buffer capacity creates a zero-filled buffer of the requested size, installs it and updates size and modification time. Both control and candidate were extracted from source. The candidate passed runtime, wait, static and PIE exec checks, initial zero-content readback, and 1,000 rounds of sparse writes, shrink and regrowth checked against a byte model. The experimental branch checks buffer capacity. The file tests cover valid empty files and do not exercise a materialized disk node whose recorded logical length exceeds its available bytes. [Experimental change](empty-growth.patch)

In the matched region probe the median sizing cost at 1 MiB fell from 126.71 to 122.26 µs. At 64 KiB it fell from 3.19 to 2.85 µs. These figures pool both access patterns, which start after sizing. An instrumented browser kernel counted 85–86 matching growths and 7.47 MiB of duplicate clears avoided per fresh headless VM, and 74–129 growths and 14.80–19.15 MiB per fresh visible-frame VM. Bytes cleared are cumulative memory traffic. [Matched stage timings](growth-stage-cost.csv) and [browser counts](growth-counts.csv)

Six timing rounds and six separate footprint rounds rotated all six orders of the three configurations. All 72 launches verified the JavaScript DOM or visible frame. Headless median time changed from 349.45 to 347.95 ms. Median first-frame time changed from 382.77 to 384.00 ms, and median first-frame peak rose from 621.05 to 637.00 MiB. Apple measured 320.22 ms headless and 318.56 ms to the visible frame on the prewarmed comparison. [Fresh browser measurements](growth-browser.csv)

Three more VMs per configuration each ran 16 fresh-profile headless Chromium processes. All 144 DOM checks and exits passed. The two Kykeon builds used the same indexed wait, best-fit allocator, shared backing lifetime, heap-growth collection, idle discard and timer sweep options, and the same aligned distribution libraries. The table shows medians across VMs of warm means over launches 2–16, and the host VM's peak physical footprint by launch 16. [Repeated browser measurements](growth-repeated.csv)

| Configuration | Warm launch (ms) | VM retired instructions (billions) | VM peak (MiB) |
|---|---:|---:|---:|
| Kykeon control | 316.90 | 3.414 | 749.36 |
| Kykeon initial file growth change | 315.49 | 3.411 | 761.50 |
| Apple | 214.86 | 1.772 | 704.10 |

The initial-growth change improved mean time in two of three pairs. Peak memory increased in two pairs. The duplicate clearing is measurable, but removing it did not improve both startup time and peak memory consistently.

A separate 24 MHz architectural-counter probe timed the synchronous portion of every VFS truncate call from guest command entry to exit, including calls outside the browser itself. Two headless controls spent 0.94 and 1.01 ms in this function, with 188 and 190 calls. Two candidates spent 0.86 and 0.79 ms, with 184 and 185 calls. In visible-frame VMs the control spent 1.76 ms twice and the candidate 1.52 and 1.49 ms. Call counts varied between runs. This measurement places the cost of this whole synchronous operation at around one millisecond in the headless workload. [Per-VM counts and ticks](ticks.csv)

A separate same-session comparison revisited the larger configuration difference. Both Kykeon configurations used the aligned root archive. Across three 16-launch VMs per configuration, the control above averaged a median of 324.17 ms warm with a 750.11 MiB median peak. The previously measured 1,280-trap child-turn kernel with every-wait discard took 360.53 ms and peaked at 705.16 MiB. Apple took 217.57 ms and peaked at 704.27 MiB. The control was faster in all three pairs and consumed more peak memory in all three. Multiple kernel settings differ between these builds. [All 144 launches](config-cpu.csv)
