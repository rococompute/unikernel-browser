# What a warmed file cache contributes to Chromium startup

Four fresh one-vCPU, 4 GiB Apple Containers each ran an untimed-conditioning calculator launch followed by three randomized blocks. Each block contained one trial per eviction group. Before every measured launch a root process checked page residency with mincore, applied POSIX_FADV_DONTNEED to the selected regular files, and checked residency again. Chromium ran as uid 1000 with a fresh profile and isolated networking. Its elapsed time covers exec through exit. Every launch computed the DOM value 42.

| Files evicted | Median startup across 12 trials |
|---|---:|
| None | 199.0 ms |
| Main Chromium executable | 642.8 ms |
| DSOs listed by the dynamic linker | 267.0 ms |
| Chromium resource packs and ICU data | 211.6 ms |
| All three groups | 704.7 ms |

Before executable eviction, the median resident count was 54,747 of 112,619 pages. After eviction it was zero. Evicting linked libraries moved their median resident count from 5,934 to 273 pages. The measured library group comprises the paths reported by the dynamic linker at startup and excludes libraries dynamically opened later. These measurements show how much Linux benefits from reusing cached file data. They do not attribute the remaining difference between two warm platforms to disk. [Residency probe](residency.c), [guest commands](one.sh) and [measurements](launches.csv).

## Replaying a real launch's resident pages

After a successful first Chromium launch in another Apple guest, mincore identified 54,871 resident executable pages in 331 runs. In a new comparison, five fresh VMs per platform and mode ran four verified calculators. The replay variant first read those ranges through pread in chunks of at most 64 KiB, totaling 224,751,616 bytes. The control simply launched the driver. Kykeon used the ELF ownership image, which supports repeated processes. The VM-process startup and the exec of the common driver are outside these guest timers.

| Platform and mode | Median preparation | Median first browser | Median preparation plus first browser | Median of launches 2–4 |
|---|---:|---:|---:|---:|
| Apple, ordinary | 0.0 ms | 765.4 ms | 765.4 ms | 245.4 ms |
| Apple, replay | 367.9 ms | 407.8 ms | 774.4 ms | 242.6 ms |
| Kykeon, ordinary | 0.0 ms | 389.8 ms | 389.8 ms | 342.5 ms |
| Kykeon, replay | 35.9 ms | 371.4 ms | 406.0 ms | 330.8 ms |

The combined column takes the median of the paired sums. Replaying the Linux file-cache footprint shifted work ahead of browser startup on both platforms. Neither platform improved its median combined first-launch time. The resident page list includes kernel read-ahead. It cannot identify which instructions ran. [Range capture and replay](replay.c), [captured ranges](chrome-pages) and [all launches](replay.csv).

A Kykeon-only control tested one-byte reads directly from the immutable archive during guest startup. Six fresh VMs per workload and mode ran all mode permutations. Reading every captured page took 14.4 ms in the headless guest, while sampling every fourth page within a range took 14.3 ms. The browser-only medians were 340.4 and 342.2 ms compared with 356.8 ms for ordinary startup. The host timer, which includes VM launch and shutdown, measured 558.2 and 558.6 ms against 557.5 ms. [Guest and host timings](guest-touch.csv).

## Pages actually accessed by Kykeon

A diagnostic HVF tender protected the 16 KiB archive pages intersecting the main executable. On the first guest read or instruction fault it recorded the page and restored its original read/execute protection. Two fresh VMs per workload verified the DOM or Xvfb frame. The two headless trials accessed the same 9,661 pages, with an instruction fetch first on 6,466. The two headful trials accessed the same 9,152 pages, with an instruction fetch first on 5,972. Across workloads, 8,988 pages overlapped. This records accesses through the archive mapping, including reads made by the guest kernel. Page zero and the final partial page also contain bytes outside the executable. [Ordered access traces](first-access.csv.gz), [section breakdown](sections.csv) and [trace patch](first-access.patch).

Another candidate read just the first 1,024 pages from the first headless trace, in access order, at guest initialization. On the ownership guest this took about one millisecond and produced mixed results. A release-shaped holdout rotated shipping Kykeon, two modes of the instrumented guest and preloaded Apple Container across 12 fresh VMs per workload. Compared to its same-image control, touching the pages moved the headless browser median from 357.6 to 358.3 ms and headful from 367.5 to 382.8 ms. [Profile trials](profile-touch.csv) and [holdout](profile-holdout.csv).

A third variant did up to 32 page reads between nonblocking network readiness checks before a scheduled sleep. It stopped at the first executable segment registration and skipped work close to the guest deadline. In the reversed-workload holdout, it touched a median of 9,360 pages headless, reducing browser time from 362.4 to 353.6 ms and host wall time from 564.9 to 560.5 ms. Headful moved from 369.8 to 394.8 ms and host wall time from 591.9 to 630.6 ms. The training list belongs to one specific binary. None of these variants is enabled by default. [Idle trials](idle-prefetch.csv) and [holdout](idle-holdout.csv).
