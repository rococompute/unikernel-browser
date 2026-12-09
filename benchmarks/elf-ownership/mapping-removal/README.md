# Library placement and mapping removal

These experiments follow the [shared-library segment alignment measurement](../loader-audit/segment-alignment/README.md). The tests used the calculator DOM and a verified X11 frame. Fresh Kykeon tests used a release-derived guest and repeated launches used the ELF ownership guest. Each VM had one vCPU and 4 GiB.

## Preserving the original libraries

The first prototype requests 64 KiB alignment for an unhinted private anonymous inaccessible reservation of at least 128 KiB with a non-page-multiple length. It falls back to the ordinary allocator if the aligned allocation fails. A successful traced Chromium version launch issued 278 mmap calls on both kernels. The number of munmap calls fell from 164 to 85. Six interleaved rounds gave a headless median of 419.5 ms against 423.6 ms on release. The visible frame took 413.8 ms against 394.9 ms, with respective peak footprints of 638.2 and 620.9 MiB. [Reservation placement patch](align-reserve.patch)

A second prototype remembers the immutable allocator free list and the bounds of its most recent allocation or reservation. A contained, valid request can skip a reserve operation while the free list retains its identity. The instrumented kernel took this path 79 times in one version launch. The offline runtime suite passed. The six-round headless median rose from 406.4 to 416.0 ms. Both sixteen-launch pairs reduced retired instructions, with mixed results for time and memory. [Reservation cache patch](reserve-witness.patch)

## Separating alignment from the extra system calls

Another guest requested 64 KiB placement for unhinted, private, read/execute file mappings at offset zero. It used the experimental libraries with their load segment alignment reduced to 4 KiB. The version trace placed all 79 initial executable file mappings on 64 KiB boundaries and issued six unmaps. The same libraries on the standard kernel aligned three of 79 initial mappings. Fresh headless startup improved from 464.3 ms and 567.9 MiB for the original release to 446.1 ms and 555.2 MiB for the experimental combination. The verified frame took 553.2 ms against 424.9 ms. Restoring the observed mapping alignment did not recover frame time in this comparison. [File placement patch](aligned-file.patch)

## Reusing mapping-list entries

Kykeon subtracts the unmapped interval from each range in a process list. The shipping implementation rebuilds the result through a reversed list. One prototype finds the last overlapping entry, rebuilds through that entry, and reuses the remaining list. A second prototype also remembers a previously scanned suffix and the interval it established as clear. Both use bounded stack space. The differential check compared 100,000 lists and removals against the original algorithm and exercised a 200,000-entry list. The gap cache passed another 200,000 operations across lists with shared tails. Both candidate kernels passed the offline runtime suite. [Suffix patch](range-suffix.patch) and [gap-cache patch](range-gap.patch)

In a traced version launch, 335 removals operated on lists totaling 33,900 entries. The first prototype could reuse 33,381 entries after the last overlap. The gap cache examined 8,883 entries in its search pass, with additional work to rebuild the affected prefixes. The 64-launch tests of suffix reuse gave opposite outcomes in their two matched pairs. In one pair, time per warm launch rose from 392.2 to 444.6 ms and peak footprint fell from 998.6 to 978.4 MiB. In the other, time fell from 398.1 to 391.4 ms and peak footprint rose from 977.2 to 1,004.0 MiB. The gap cache produced nearly identical retired instruction counts to its control over 16 launches. [Per-removal measurements](removal-trace.csv) and [per-launch measurements](persistent.csv)

The first six fresh rounds favored suffix reuse for both workloads. A twelve-round repeat reversed its visible-frame result. The frame took 478.0 ms and 647.7 MiB on the candidate, 394.5 ms and 628.0 MiB on release, and 357.5 ms and 990.1 MiB on preloaded Apple. Headless medians in that repeat were 401.4, 404.4 and 358.3 ms respectively. [Fresh results](fresh.csv)

## Locating the variable first-frame delay

A separate 12-round comparison added navigation, script-entry, canvas-context and draw markers to the page while retaining the pixel check. Each of the six orders ran twice. Median verified frame time was 522.4 ms on release, 503.1 ms with the modified headers and 395.6 ms with the modified headers and aligned file placement. This ordering differed from the uninstrumented file-placement batch.

Within each candidate, the interval from response end to script entry accounted for much of the spread. On release it took a median 61.3 ms in the four fastest frames and 303.3 ms in the four slowest. With the modified headers the corresponding intervals were 79.0 and 297.5 ms. With aligned file placement they were 51.9 and 201.9 ms. These intervals include time waiting for the renderer to run. They identify when the delay occurred. Attributing it to a particular renderer or kernel operation requires additional evidence. [Frame phase measurements](frame-phases.csv)

The [renderer scheduling investigation](../renderer-script-entry/README.md) matched those intervals to explicit yields, pending syscalls and work by other processes.
