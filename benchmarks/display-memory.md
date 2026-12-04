# Chromium time and memory on Apple M4 Pro

## Shipping macOS runner with immediate polling

The M4 Pro ran Solo5 runner `692d536` with the shipping Soma readiness guest `50170c4` and the same arm64 Chromium build used in Apple Container. Each trial started a new one-vCPU VM with 4 GiB configured. The second batch reversed workload and platform order. Each cell pools twelve startup timings or six separately measured macOS VM-process lifetime peaks. All 108 trials passed the calculator DOM or Xvfb digit-readback check. Timings exclude VM boot and deliberate preloading. The Apple preloaded footprint includes the cached files.

| Platform | JavaScript to exit (ms) | Peak footprint (MiB) | Xvfb to verified frame (ms) | Peak footprint (MiB) |
|---|---:|---:|---:|---:|
| Solo5 | 367.50 | 568.65 | 365.05 | 620.30 |
| Apple fresh | 723.20 | 671.85 | 691.45 | 687.75 |
| Apple preloaded | 321.50 | 961.50 | 317.50 | 989.35 |

The changed runner reduced the host cost of an immediate poll from 14.88 to 0.18 µs in a poll-heavy probe. In the direct runner comparison, fresh-browser median times moved by less than 1 ms. Two persistent guest pairs averaged about 4 ms faster over launches 2–16, with mixed peak footprint results. [Release trials](immediate-poll-release.csv) and [runner comparison](elf-ownership/README.md#immediate-kqueue-polling-in-the-macos-solo5-runner).

## Shipping build with direct readiness masks

The Soma kernel at `50170c4` reproduced the independently measured image byte for byte (SHA-256 `44927a74e3a366b3f5cef41fe13fb469ea89ba3a4457bf3913007d9d1d847b36`). The four runtime and executable probes passed. All eight headless and headful rendering cases passed, with matching viewport pixel digests on both platforms. All 54 fresh-VM trials below used the same arm64 ungoogled Chromium 156.0.8078.79 executable on an Apple M4 Pro, one vCPU and 4 GiB configured per VM.

| Platform | JavaScript to exit (ms) | Peak footprint (MiB) | Xvfb to verified frame (ms) | Peak footprint (MiB) |
|---|---:|---:|---:|---:|
| Solo5 | 384.00 | 567.8 | 403.65 | 628.2 |
| Apple fresh | 722.05 | 671.8 | 688.45 | 686.8 |
| Apple preloaded | 325.65 | 961.4 | 326.20 | 990.6 |

Times are medians of six runs and exclude boot and preloading. Footprints are medians of three separate macOS VM-process lifetime peak measurements and include preloading. Headless Chromium computed 42 and exited. Headful timing includes Xvfb startup through pixel readback of both calculator digits. Preloaded Apple read Chromium and its libraries before timing, plus Xvfb and keyboard data in the headful case. [Individual trials](soma-ready-release.csv) and [matched control, syscall and repeated-launch measurements](elf-ownership/README.md#zero-timeout-epoll-waits-by-registration-count).

## Shipping build with direct namespace gettid

The Soma kernel at `432dbfb` reproduced the independently measured image byte for byte (SHA-256 `32951b740158292cefdc2fd956c6ca99e1b8c7f54ec9b767585785b9448000c9`). The four runtime and executable probes passed. All 54 fresh-VM trials below used the same arm64 ungoogled Chromium 156.0.8078.79 executable on an Apple M4 Pro, one vCPU and 4 GiB configured per VM.

| Platform | JavaScript to exit (ms) | Peak footprint (MiB) | Xvfb to verified frame (ms) | Peak footprint (MiB) |
|---|---:|---:|---:|---:|
| Solo5 | 378.35 | 567.3 | 408.75 | 614.0 |
| Apple fresh | 723.90 | 672.2 | 691.25 | 685.9 |
| Apple preloaded | 321.20 | 961.4 | 319.00 | 991.4 |

Times are medians of six runs and exclude boot and preloading. Footprints are medians of three separate macOS VM-process lifetime peak measurements and include preloading. Headless Chromium computed 42 and exited. Headful timing includes Xvfb startup through pixel readback of both calculator digits. Preloaded Apple read Chromium and its libraries before timing, plus Xvfb and keyboard data in the headful case. [Individual trials](soma-gettid-release.csv) and [matched control, syscall and repeated-launch measurements](elf-ownership/README.md#returning-the-namespace-thread-id).

## Shipping build after deferring data syscall callbacks

The Apple M4 Pro ran identical arm64 ungoogled Chromium 156.0.8078.79 executables with a fresh profile and a new one-vCPU, 4 GiB VM for each trial. The release includes the Soma change at `1beebef`. Its kernel SHA-256 is `33118315cc54a3aaeabfb185532c9f91bd580c6b0be7fc1e2d4f43d458730e5a`. All 54 release trials and all 54 preceding control trials passed. The release also passed the four guest runtime and executable probes.

| Platform | JavaScript to exit (ms) | Peak footprint (MiB) | Xvfb to verified frame (ms) | Peak footprint (MiB) |
|---|---:|---:|---:|---:|
| Kykeon/Solo5 | 383.15 | 567.3 | 376.45 | 647.1 |
| Apple fresh | 727.40 | 671.1 | 685.50 | 686.2 |
| Apple preloaded | 293.25 | 961.2 | 325.25 | 992.1 |

Each cell reports a median of six guest timings or three separately measured macOS VM-process lifetime peak physical footprints. Timing excludes VM boot and any preloading. The Apple preloaded case read browser and library files before launch, plus Xvfb and keyboard data for the headful workload. Headless verified JavaScript produced 42 and Chromium exited successfully. Headful verified the rendered calculator digits by pixel readback. The host filesystem cache remained available. [Release and control measurements](soma-data-routing-startup.csv) and [64-launch experimental guest measurements](elf-ownership/README.md#allocation-in-the-data-syscall-handler).

## Shipping build after namespace child collection

All 54 trials passed with one vCPU and 4 GiB per fresh VM on the Apple M4 Pro. The Solo5 image SHA-256 was `5c91889f3501cf94fe8b50d2ca1d2c690c30b247ef891aeb3a3a16aa2e48895d`. Each row gives the median of six guest timings and three separate VM-process lifetime peak measurements per workload. Chromium computed 42 and exited headless, or displayed both digits on Xvfb for pixel readback. Guest timings exclude boot and deliberate preloading. Preloaded Apple footprints include the cached files.

| Platform | Headless JavaScript to exit (ms) | Peak VM footprint (MiB) | Headful Xvfb to verified frame (ms) | Peak VM footprint (MiB) |
|---|---:|---:|---:|---:|
| Kykeon/Solo5 | 397.60 | 568.7 | 369.30 | 639.8 |
| Apple fresh | 745.85 | 671.6 | 709.00 | 684.4 |
| Apple preloaded | 333.10 | 961.3 | 291.10 | 990.6 |

[Individual trials](soma-namespace-wait.csv) and [paired long-lived guest results](elf-ownership/README.md#process-table-after-a-consuming-namespace-wait)

## Shipping build before namespace child collection

The Apple M4 Pro ran the same ungoogled Chromium 156.0.8078.79 binary in 90 fresh VMs, each with one vCPU and 4 GiB configured. Solo5 used the shipping Soma-based kernel with SHA-256 `cb3e899abc05d58c4671d7661a3cedb017075b47ecc5afb64864b8920125a78c`. Chromium computed 42 and exited in every headless run. Every headful run started Xvfb and verified the rendered calculator digits by pixel readback.

| Platform | Headless JavaScript to exit (ms) | Peak VM footprint (MiB) | Headful Xvfb to verified frame (ms) | Peak VM footprint (MiB) |
|---|---:|---:|---:|---:|
| Kykeon/Solo5 | 396.35 | 568.6 | 452.70 | 627.9 |
| Apple fresh | 740.80 | 671.7 | 710.40 | 686.6 |
| Apple preloaded | 336.30 | 961.8 | 334.90 | 991.1 |

The benchmark rotated platform order and reports medians of 12 guest timings and three separate host VM-process lifetime peak measurements per cell. The fresh Apple case used a cached local image. The preloaded Apple case also read browser and library files into the guest cache before timing, plus Xvfb and keyboard data for the headful run. Guest timing excludes boot and preload. Peak footprint includes both. [Individual trials](soma-browser-rematch.csv)

## December 4 shipping build remeasurement

On an Apple M4 Pro with macOS 26.6.1 and Apple Container CLI 0.1.0, each trial booted a fresh VM with one vCPU, 4 GiB configured RAM and the same arm64 ungoogled Chromium 156.0.8078.79 binary. Solo5 used the shipping Soma-based guest kernel (SHA-256 `cb3e899abc05d58c4671d7661a3cedb017075b47ecc5afb64864b8920125a78c`). The Linux cases used the same image, with browser and library files explicitly read into the guest cache only in the preloaded case. The host filesystem cache could remain warm across trials.

| Platform | Headless JavaScript to exit (ms) | Peak VM footprint (MiB) | Headful Xvfb startup to verified frame (ms) | Peak VM footprint (MiB) |
|---|---:|---:|---:|---:|
| Kykeon/Solo5 | 386.10 | 568.9 | 408.25 | 656.6 |
| Apple Container, fresh | 746.50 | 671.5 | 738.75 | 687.2 |
| Apple Container, files preloaded | 332.10 | 962.0 | 358.75 | 989.4 |

All 90 trials passed. Each cell reports the median of 12 guest timings or three separate macOS VM process lifetime peak measurements. Timing starts inside the guest, after boot and any preloading. Headless Chromium computed 42 and exited. Headful timing includes Xvfb startup through readback of the expected calculator digits at 800×600. Solo5 headful timing ranged from 388.6 to 615.6 ms across the 12 runs. This compares the shipping configurations and does not isolate the effect of the implementation language. [Individual trials](soma-browser-confirmation.csv) and [footprint between launches in persistent experimental guests](elf-ownership/README.md#vm-footprint-between-launches).

## Disposable headless profiles with shader disk caching disabled

The headless DOM fixture now disables Chromium's GPU shader disk cache on both platforms. In a fresh VM the shipping Solo5 kernel computed 42 and exited in 395.70 ms at 568.1 MiB peak physical footprint. Fresh Apple Container took 751.35 ms at 672.0 MiB, and Apple with Chromium and library files preloaded took 337.05 ms at 961.8 MiB. With shader disk caching enabled in the same batch, the three results were 396.90 ms / 572.6 MiB, 743.75 ms / 673.3 MiB, and 342.60 ms / 962.4 MiB. All 90 launches passed on one vCPU and 4 GiB configured per fresh VM. Each result uses 12 guest timings and three separate lifetime peak measurements.

The main saving appears when one VM launches processes with many separate profiles. Across 16 fresh profiles, disabling disk persistence removed 24.39 MiB of monitored cache files on each platform and reduced the combined Solo5 kernel's lifetime peak by 60.09 MiB. Reusing one profile gave similar memory peaks with either setting. [Fresh-VM measurements](elf-ownership/shader-head.csv) and [repeated-launch method and results](elf-ownership/README.md#chromium-shader-disk-cache-on-fresh-profiles).

## December 4 release with combined page publication

The shipping build applies the checked Soma page publication change. Its SHA-256 digest matched the independently linked candidate used for the paired measurements. The normal launcher computed 42 and exited successfully. The runtime, fixed ELF and PIE probes passed with both ordinary and forced block extents. The headless and headful compatibility suite passed at both window sizes on both platforms.

| Platform | JavaScript to exit (ms) | Peak VM footprint (MiB) | Xvfb startup to verified digits (ms) | Peak VM footprint (MiB) |
|---|---:|---:|---:|---:|
| Kykeon/Solo5 | 397.75 | 573.6 | 397.10 | 622.0 |
| Apple Container, fresh | 739.70 | 672.5 | 713.65 | 684.8 |
| Apple Container, files preloaded | 340.30 | 962.8 | 331.05 | 988.5 |

All 90 launches passed on the M4 Pro. Every run used a fresh VM, one vCPU, 4 GiB configured RAM and the same arm64 Chromium binary. Times are guest startup medians from 12 runs. The separate footprint measurements use the median of three macOS VM process lifetime peaks. Preloading happens before the guest timer and contributes to physical footprint. The direct release-versus-control batch measured a 0.80 ms improvement for JavaScript and a 5.25 ms improvement for the verified frame. [Shipping release trials](soma-page-publication.csv) and [paired control trials](elf-ownership/release-publish.csv).

## December 4 release comparison after the Soma changes

The shipping Solo5 image and Apple Container ran the same arm64 ungoogled Chromium 156.0.8078.79 binary on an Apple M4 Pro. Each trial started a fresh VM and browser profile with one vCPU and 4 GiB configured. All 90 trials passed. Each timing is the median of 12 launches, and each footprint is the median of three separate measurements of the macOS VM process's lifetime peak physical footprint.

| Platform | Headless JavaScript to exit (ms) | Peak (MiB) | Headful startup to verified frame (ms) | Peak (MiB) |
|---|---:|---:|---:|---:|
| Kykeon/Solo5 release | 404.95 | 571.4 | 441.60 | 627.5 |
| Apple Container, fresh | 750.55 | 672.1 | 719.40 | 685.9 |
| Apple Container, files preloaded | 339.45 | 962.3 | 333.15 | 989.2 |

The headless test checked the calculated DOM result (42) and successful process exit. The headful test checked the illuminated segments of both digits using the same Xvfb pixel probe on both platforms. Guest timing excludes VM boot, teardown and deliberate preloading. The Linux headless timer includes namespace setup. Preloading reads Chromium and library files into the guest cache, plus Xvfb and keyboard data for the display fixture. The preloaded footprint includes those cached pages. This measures the current release across platforms. Attributing a change to the Soma rewrite would require a matched pre-rewrite image. [Individual measurements](soma-release-final.csv).

## December 4 release repeat on the M4 Pro

All 162 runs passed with the same release image, Chromium binary, resource limits and fixtures as the December 4 remeasurement below. Each platform started in a fresh VM for every run. Apple preloading read Chromium and its libraries into the guest file cache, plus Xvfb and keyboard data for the screenshot.

| Workload | Platform | In-guest startup (ms) | Whole command (ms) | Peak VM physical footprint (MiB) |
|---|---|---:|---:|---:|
| JavaScript to exit | Solo5 | 404.8 | 657.0 | 571.5 |
| JavaScript to exit | Apple fresh | 812.2 | 1,661.1 | 673.1 |
| JavaScript to exit | Apple preloaded | 354.9 | 1,753.5 | 963.1 |
| Xvfb pixel readback | Solo5 | 394.3 | 669.8 | 616.6 |
| Xvfb pixel readback | Apple fresh | 740.7 | 1,606.9 | 686.7 |
| Xvfb pixel readback | Apple preloaded | 353.6 | 1,775.2 | 988.6 |

Each row reports medians from 12 guest timings, 12 separate host timings and three separate lifetime peak measurements. The host timer includes launch, preloading where enabled, fixture verification and teardown. The headless guest timer uses Kykeon’s process completion time and shell timestamps around namespace setup and execution on Apple. Both screenshot guest times use the same frame probe. [Individual measurements](soma-release-rerun.csv).

## December 4 release remeasurement

The M4 Pro ran the same arm64 ungoogled Chromium 156.0.8078.79 binary on the Soma-based Kykeon release and on Linux in Apple Container. Each trial used a fresh VM, one vCPU, 4 GiB of configured RAM and a new browser profile. The local JavaScript fixture had to return 42 and exit successfully. The headful fixture had to display both digits on Xvfb and pass pixel readback.

| Platform | JavaScript to exit (ms) | Peak VM footprint (MiB) | Startup to verified screenshot (ms) | Peak VM footprint (MiB) |
|---|---:|---:|---:|---:|
| Kykeon / Solo5 | 396.15 | 569.7 | 392.20 | 613.9 |
| Apple Container, fresh | 812.35 | 672.9 | 760.85 | 686.4 |
| Apple Container, preloaded | 359.55 | 962.7 | 359.40 | 990.1 |

The medians cover 12 timings and three separate macOS VM-process peak physical footprint measurements per workload and platform. All 90 launches passed. The fresh Apple VM used the cached local image. The preloaded VM additionally read the browser and libraries, plus Xvfb and its keyboard data for the screenshot, before starting the guest timer. Host filesystem caches were available to all three configurations. The browser image SHA-256 was `a070185fecf1bc76ff422537c5bddaee5357ac8658bd3fbf39076243804b92ec`.

Measured from the host, including VM startup, optional preloading and teardown, JavaScript took 667.05 ms on Solo5, 1,624.25 ms on fresh Apple and 1,714.25 ms on preloaded Apple. For the screenshot the complete commands took 661.55, 1,594.65 and 1,726.30 ms respectively. All 72 launches passed, with all six platform orders run twice per workload.

A separate paired test limited glibc to one malloc arena in the guest. Across ten timings per configuration, JavaScript startup moved from 398.30 to 396.95 ms and screenshot startup from 382.85 to 379.15 ms. In three footprint measurements per configuration the screenshot peak rose from 612.4 to 638.8 MiB. The release keeps the default allocator settings. [Individual timing and footprint measurements](soma-guest-platform-repeat.csv).

### Starting another process in the same guest

Each VM ran four launches of the same workload, using the same static [arm64 timing wrapper](repeated-launch.c) on both platforms. The wrapper times exec through child exit, checks the output and uses a new output file and browser profile for each launch. To build it, run `zig cc -target aarch64-linux-musl -static -O2 benchmarks/repeated-launch.c -o repeated-launch`. Run the wrapper as the browser user with `libraries`, `version` or `dom` as its argument in a fresh browser guest.

| Workload, median ms | Solo5 first → fourth | Fresh Apple first → fourth | Preloaded Apple first → fourth |
|---|---:|---:|---:|
| Dynamic loader dependency listing | 19.85 → 7.69 | 39.21 → 0.86 | 1.63 → 0.88 |
| Chromium version and exit | 26.91 → 11.80 | 120.44 → 7.93 | 12.18 → 8.05 |

Each of these cases completed four launches in six independent VMs. Reusing the guest reduced costs on both platforms. On the fourth dependency listing Solo5 still spent about 6.8 ms longer than Apple in a path that runs before any Chromium child processes start. This measures the complete dependency-listing command, including its output and exit.

For full JavaScript runs, fresh Apple went from 792.08 to 211.60 ms and preloaded Apple from 354.22 to 210.08 ms. In three separate Solo5 VMs, launch one returned 42 and launch two failed. The guest logged `execve /opt/chromium/chrome: out of memory for ET_DYN image` and Chromium reported that its zygote exited prematurely. Kykeon's ELF loader requests a single aligned address range for the position-independent executable. These runs establish that the allocation failed. They do not establish whether insufficient free space, fragmentation or retained allocations caused it. [Individual launches, including failures](repeated-browser-launch.csv).

#### Why the second executable allocation failed

A clean build of the Soma release reproduced the shipped kernel byte for byte. A diagnostic on that build captured free address ranges immediately before each allocation of at least 256 MiB. Chromium requested one 303,304,704-byte range (289.25 MiB), aligned to 64 KiB. On all three second launches that failed, the allocator still had 1,554–1,555 MiB free across 228 ranges. Its largest range was 257–259 MiB.

The loader reserves the full interval from the lowest to highest loadable ELF segment for a position-independent executable, but records only the constituent segment intervals for eventual release. The gaps between segments stay reserved after the process exits. Four consecutive version commands illustrate the effect without launching a renderer. Before each exec, the number of free ranges was 2, 6, 10 and 14. Total free space fell by 324 KiB per launch, while the largest contiguous range fell from 2,280 to 1,499 MiB. [Allocator observations for all six VMs](pie-reservation.csv).

A [Soma experiment](pie-reservation.patch) returns the entire allocated interval as the image's owned range. A checked property covers the success and failure continuations of the ELF allocation. Verifying all 13 properties and extracting the policy with the additional theorem produced the same program as the measured candidate. This changes the ranges that exec publishes as file mappings and that fork scans. A release fix needs to account for reserved gaps at cleanup while preserving the original loadable segments for file reporting and snapshots.

| Four successive calculator launches in one VM | First launch (ms) | Fourth launch (ms) | Lifetime peak VM footprint (MiB) |
|---|---:|---:|---:|
| Solo5 reservation experiment | 408.68 | 359.55 | 695.90 |
| Fresh Apple Container | 785.21 | 211.25 | 687.66 |
| Preloaded Apple Container | 349.71 | 215.51 | 973.44 |

Each of the six platform orders ran once. Every launch used a new profile, computed 42, and exited successfully. The VM footprint covers all four launches. Timings in this table include the host footprint sampler. Three additional Solo5 VMs completed four consecutive calculator launches without sampling. [Per-launch timings and footprint measurements](pie-reservation-browser.csv).

Two independent batches compared single launches on the release, the experiment and preloaded Apple. Each ran 12 timings and three separate footprint measurements per workload and configuration, with all six platform orders. The second batch ran screenshots first.

| Batch and workload | Release / experiment / Apple (ms) | Release / experiment / Apple peak (MiB) |
|---|---:|---:|
| First, headless JavaScript | 407.70 / 405.25 / 355.80 | 570.5 / 572.9 / 962.9 |
| First, verified screenshot | 472.05 / 379.20 / 354.00 | 614.5 / 614.9 / 989.7 |
| Repeat, headless JavaScript | 402.00 / 404.40 / 357.05 | 571.0 / 573.2 / 963.2 |
| Repeat, verified screenshot | 369.30 / 397.00 / 354.90 | 621.5 / 618.9 / 991.4 |

All 180 launches passed. The candidate passed all eight browser compatibility cases and the runtime, static exec and PIE exec checks under normal and forced block extents. The screenshot improvement reversed between batches. Full reservation accounting restored repeated launches, while preloaded Apple was faster in the guest on both workloads in both batches.

#### Preserving ELF ownership across fork and exec

A 48 MiB static PIE reproduced two failures. The release stopped after 46 successful fork-and-exit cycles, while a single PID reached image 40 before replacement failed. Returning the entire reservation on exit fixed the first probe. During same-PID exec the kernel also discarded the old process mapping list. Immediately freeing those ranges corrupted a surviving child's copy-on-write image.

A new experiment separately tracks reservation padding, retains images while descendant processes borrow them and defers retirement until the replacement exec commits. The same-PID and child-exit probes both reached 64. A forked child could resume after a failed exec and still access its private bytes. The candidate passed the runtime, static exec and PIE exec checks with ordinary and forced archive extents, and all eight cross-platform browser compatibility cases.

Across six VMs per platform, Chromium launch 16 took 414.88 ms on the candidate, 408.64 ms on the earlier full-reservation control and 217.74 ms on Apple. Their lifetime VM peaks were 1,088.27, 1,085.07 and 720.66 MiB. [Experiment, reproduction commands and individual results](elf-ownership/README.md).

A follow-up traced the loss of low guest memory between launches 4 and 16 to retained shared-file backing. An experimental collector and allocator brought launch 16 to 356 ms and the lifetime peak to 877 MiB. Fresh Apple in the same batch took 204 ms and peaked at 721 MiB. The combined guest stopped after 38–39 fresh-profile launches in the 64-launch test. [Backing lifetime, controls and longer runs](elf-ownership/README.md#backing-lifetime-prototype).

#### Returning gaps after loading the executable

A second [Soma loader experiment](pie-load-padding.patch) returns whole-page gaps between ordered loadable segments after a successful dynamic image load. It retains the original segment records for fork and file mappings. Overlapping segments advance the covered end to their maximum end. Unordered or wrapping ranges disable gap reclamation for that image. The existing ELF checks and the three new padding examples passed Soma verification. The guest passed all eight browser compatibility cases and the runtime, static exec and PIE exec checks with normal and forced block extents.

| Workload and batch | Release / experiment / preloaded Apple time (ms) | Release / experiment / preloaded Apple peak (MiB) |
|---|---:|---:|
| Headless JavaScript, first | 399.65 / 395.70 / 352.05 | 571.9 / 571.7 / 962.5 |
| Headless JavaScript, repeat | 406.95 / 402.25 / 348.00 | 573.5 / 571.6 / 962.7 |
| Verified screenshot, first | 380.50 / 374.85 / 353.60 | 644.0 / 619.5 / 989.8 |
| Verified screenshot, repeat | 380.95 / 384.40 / 355.10 | 619.0 / 620.4 / 990.4 |

All 180 single-launch trials passed, with 12 uninstrumented timings and three separate footprint trials per case in each batch. For four successive calculator runs per VM, the early-release guest reached a median peak of **895.8 MiB** across six VMs, versus **687.7 MiB** for fresh Apple and **974.1 MiB** for preloaded Apple. The earlier full-reservation experiment peaked at 695.9 MiB in a separate four-launch batch.

**Time before navigation.** Six fresh VMs per platform each ran four calculator launches with new profiles. The fixture recorded its navigation time origin and when it computed 42. The parent recorded exec, DOM output and child exit. Each guest's real-time and monotonic elapsed measurements agreed within 1 ms. Median fourth-launch intervals follow. Individual phase medians can sum to a different value from the median total.

| Fourth launch (ms) | Solo5, early release | Fresh Apple | Preloaded Apple |
|---|---:|---:|---:|
| Exec to navigation time origin | 307.48 | 154.19 | 153.82 |
| Navigation origin to computed result | 11.05 | 8.60 | 8.50 |
| Result to observed DOM output | 24.96 | 15.95 | 13.78 |
| DOM output to exit | 19.26 | 36.73 | 39.76 |
| Total | 363.35 | 215.25 | 215.71 |

Three separate diagnostic VMs timed the allocator's raw zero fills of 256 KiB or larger. On the first launch these covered a median 163.45 MiB in 0.69 ms. On the fourth they covered 1,547.51 MiB in 6.01 ms. These byte totals count repeated operations on a range. They measure work requested from the allocator and do not represent resident memory. [Browser, phase, memory and zero-fill trials](pie-gap-startup.csv).

A library constructor in a separate diagnostic recorded the first execution of code in the main browser, each of two zygote executables and the utility executable. The wrapper recorded the page's navigation time origin as before. Six VMs per platform completed all four launches. The table gives the median duration **between** successive markers on the fourth launch.

| Fourth-launch interval (ms) | Solo5, early release | Fresh Apple | Preloaded Apple |
|---|---:|---:|---:|
| Exec to main browser constructor | 13.14 | 8.71 | 9.06 |
| Browser to first zygote constructor | 28.15 | 16.37 | 17.52 |
| First to second zygote constructor | 16.36 | 1.82 | 0.95 |
| Second zygote to utility constructor | 33.01 | 33.28 | 33.06 |
| Utility constructor to navigation origin | 211.62 | 92.27 | 92.12 |

The last interval accounts for about 120 ms of the difference. Other browser processes run during it, and a renderer forked without exec does not emit a constructor marker. The interval identifies where to trace renderer creation, scheduling and navigation dispatch. [Individual intervals and longer runs](repeated-exec-phases.csv).

**Sixteen launches in a single VM.** Both loader experiments and fresh Apple completed 16 separate Chromium processes per VM, including with a single reused profile. Each launch computed 42 and exited successfully. Three VMs per configuration ran in rotated order. The peak covers the whole VM lifetime, and the time is for launch 16.

| Platform | New profile each launch, time / peak | Same profile each launch, time / peak |
|---|---:|---:|
| Solo5, early release of gaps | 407.21 ms / 1,095.86 MiB | 382.27 ms / 1,022.17 MiB |
| Solo5, full reservation | 401.80 ms / 1,088.75 MiB | 381.29 ms / 902.17 MiB |
| Fresh Apple Container | 212.05 ms / 720.56 MiB | 196.98 ms / 681.49 MiB |

Profile reuse reduced the lifetime peak on all three platforms. Both Solo5 experiments still used more memory than Apple across 16 launches. These measurements bound the cost of repeated process startup. They do not measure a single Chromium process browsing 16 pages.

#### Memory between browser launches

Each guest launched Chromium 16 times with new profiles. After verifying the DOM and exit status, the driver printed a marker and slept for 200 ms. The host sampled the VM process's current and lifetime peak physical footprint 50 ms after detecting each marker with macOS `proc_pid_rusage`. The table shows medians over three VMs per row on the M4 Pro. Solo5 used the full ELF reservation experiment to support successive launches. The launch timer covers exec through exit. Maintenance requested by the driver runs outside that timer.

| Platform and experiment | Idle after launch 1 (MiB) | Idle after launch 4 (MiB) | Idle after launch 16 (MiB) | Lifetime peak by launch 16 (MiB) | Launch 16 (ms) |
|---|---:|---:|---:|---:|---:|
| Solo5, original host runner | 575.1 | 698.8 | 1,081.8 | 1,081.8 | 426.47 |
| Fresh Apple Container | 675.1 | 687.0 | 720.2 | 720.2 | 260.58 |
| Solo5, replace large zeroed host mappings | 552.8 | 638.2 | 934.7 | 940.6 | 427.14 |
| Same runner, also reclaim free extents after exit | 324.2 | 393.1 | 659.3 | 876.7 | 438.03 |
| Same runner, reclaim large allocations as the allocator frees them | 468.6 | 547.3 | 844.1 | 934.4 | 445.75 |

**Where the memory went.** Between the first and sixteenth exits on Solo5, free space in the low guest allocator fell from 2,226.8 to 2,109.0 MiB. Its separate frame allocator held four 2 MiB chunks at both samples. The OCaml heap grew from 17.4 to 134.8 MiB. Those counters cover different parts of the guest. On the host, physical footprint grew by 506.6 MiB. In a separate series, removing all 16 profiles deleted 1,968 files containing 39.4 MiB per VM. A full major collection followed by compaction reduced the OCaml heap to 21.1 MiB. Host footprint still measured 1,087.7 MiB. Collecting every fourth launch instead brought the sixteenth-exit footprint to 1,070.8 MiB.

**Returning physical pages.** Asking the existing host zero primitive to clear the aligned interiors of free extents of at least 256 KiB after each exit left 1,089.6 MiB charged at exit 16. An [experimental HVF runner](host-zero-remap.patch) replaced validated, uniformly protected user-memory interiors of at least 4 MiB with fresh anonymous backing. It stops using the old guest mapping before replacement and restores the same guest permissions. With this runner, reclaiming free extents after every exit brought idle memory below Apple. Launch 16 also incurred 3.63 ms of separately timed reclamation. The lifetime peak remained 21.7% higher than Apple's. A [Soma allocator experiment](release-large-ranges.patch) returned the aligned interiors of individual large releases during normal execution. Its timing includes the cost of reclaiming them. [Per-launch host and guest counters, timings and maintenance](repeated-browser-idle-memory.csv).

Two single-launch batches used the standard release ELF policy, 12 timing trials and three independent peak samples per workload and platform. With the experimental runner alone, JavaScript took 414.40 ms versus 410.20 ms for the control. Screenshot time was 397.10 versus 515.40 ms, and its peak rose to 649.8 from 630.1 MiB. In the second batch, the runner and Soma release policy together took 404.35 ms and 556.3 MiB for JavaScript versus 403.65 ms and 573.6 MiB for their control. The verified screenshot took 386.95 ms and 611.7 MiB versus 383.30 ms and 619.1 MiB. Preloaded Apple took 360.10 ms and 357.30 ms respectively in that batch. All 180 launches passed. Both experimental configurations also passed the runtime and exec probes in both archive modes, including an 8 MiB guarded zero-fill check, and the eight cross-platform compatibility cases. [Single-launch timings and physical footprint](host-zero-remap.csv).

#### Chromium trace of the fourth launch

Six VMs per platform ran three ordinary calculator launches and traced the fourth using Chromium's startup, loading and Blink user-timing categories, a 2 MiB trace buffer and JSON output on process exit. Each launch used a new profile and returned 42. The Solo5 guest used the full-reservation experiment. Apple preloaded the executable and libraries before the first launch.

| Chromium interval on launch four (median ms) | Solo5 | Apple Container |
|---|---:|---:|
| Browser main loop before message processing | 102.77 | 57.28 |
| Browser pre-profile initialization | 28.69 | 1.21 |
| Browser profile creation | 22.77 | 29.07 |
| StartupBrowserCreator::Start | 31.39 | 20.41 |
| Calculator renderer thread initialization | 36.90 | 21.40 |

The browser intervals are nested. Five Solo5 traces and all six Apple traces contained the calculator navigation marker needed to identify its renderer. All six traces on each platform contained the browser events.

A second Solo5 kernel recorded when a guest thread explicitly yielded to the cooperative scheduler and when its continuation ran. It also recorded synchronous syscall dispatch and completion of sleeping syscall promises. The wrapper enabled collection around launch four. Across six more VMs, the main browser thread spent 28.04–29.12 ms of its 28.93–30.00 ms pre-profile interval waiting after explicit yields. This directly accounts for most of the interval on the traced guest. [Per-VM trace intervals and wait durations](warm-startup-trace.csv).

Two additional guest instrumentation builds measured the pause queue depth and translated the calculator renderer's namespace-local main thread ID using its successful `gettid` result and the process ID in Chromium's trace. The first series matched all six renderer traces. The second matched five; the sixth trace omitted the navigation marker. Only mapped main threads enter the renderer figures.

| Fourth-launch observation (median ms) | Browser pre-profile interval | Calculator renderer initialization |
|---|---:|---:|
| First series, total interval | 29.85 | 13.96 |
| First series, elapsed after explicit yield | 28.90 | 7.17 |
| Second series, total interval | 30.49 | 22.92 |
| Second series, elapsed after explicit yield | 29.47 | 15.39 |

During the browser thread's explicit pauses, other threads spent a median 7.82 ms synchronously dispatching `mmap` in the second series. Each of the six traces included a 17,208,912-byte private anonymous `PROT_NONE` reservation. Between 3.89 and 4.33 ms of its synchronous dispatch fell in the pre-profile interval. The browser's queue-depth readings at yield had median per-run minimum and maximum values of one and three. For the renderer, the first series measured 5.97 ms of explicit waits after queue-depth readings of zero. Lwt detaches its list of paused callbacks and resets the public count before running the callbacks. A zero reading can therefore coincide with other work in the current batch. [Queue, syscall and mapping observations](warm-runnable-waits.csv).

#### Scheduling and anonymous mapping on the fourth launch

Three experiments changed the scheduler on the full-reservation guest. Each batch compared the candidate with its own unchanged control and preloaded Apple. The fourth-launch medians below cover twelve VMs per platform. All four launches in each VM computed 42 and exited successfully.

| Scheduler experiment | Solo5 control (ms) | Solo5 candidate (ms) | Preloaded Apple (ms) |
|---|---:|---:|---:|
| Shorter quantum with four paused callbacks | 352.72 | 353.49 | 212.02 |
| Longer quantum with two paused callbacks | 362.11 | 367.19 | 215.85 |
| Include detached callbacks in the runnable count | 360.56 | 380.21 | 213.64 |

Counting detached callbacks shortened Chromium's traced pre-profile initialization from 28.69 to 3.86 ms. The uninstrumented fourth launch nevertheless took 19.65 ms longer. [Individual scheduling trials](warm-scheduler-comparison.csv).

In six further VMs, the 17,208,912-byte anonymous reservation took a median 4.05 ms on launch four. Clearing the translated range accounted for 4.03 ms. The 4,203 underlying fill calls during the reservation took 0.105 ms combined and touched three contiguous physical runs. This places most of the cost in handling the guest range around the fills. Any optimization must preserve translation and clearing of each private page when a forked process reuses memory. [Per-VM mapping measurements](warm-mapping-cost.csv).

#### Cost of translating and clearing private pages

On the fourth launch, six VMs each copied 4,202 pages while servicing the 17,208,912-byte reservation. The raw frame copies took a median 1.76 ms. Installing the 4,202 page-table entries took 0.029 ms in the native mapping primitive. A separate six-VM measurement covered the whole fourth launch. Its 490 anonymous clears covered 195.10 MiB. All 4,461 raw copies inside those clears were followed by a zero fill of the same physical page. The matched copies took 1.84 ms in total. Eliminating those copies alone could recover only a small part of the fourth-launch gap.

A [Soma range-clearing experiment](soma-clear.patch) validated aligned ranges once and translated and cleared each private page in order. It used the existing full-reservation experiment as its control. Across twelve VMs per platform the fourth launch took 358.00 ms for the control, 355.14 ms for the candidate and 212.03 ms for preloaded Apple. In a separate single-launch batch with twelve timings and three peak measurements per case, headless JavaScript took 407.85 / 406.55 / 351.45 ms and peaked at 570.8 / 573.9 / 962.9 MiB. The screenshot took 434.10 / 389.70 / 354.55 ms and peaked at 644.8 / 640.6 / 990.4 MiB. The candidate passed the private memory, static exec and PIE exec probes in both disk modes, plus the eight browser compatibility cases. The screenshot difference comes from one batch.

Two further candidates [combined consecutive frame-allocation operations](fuse-map.patch) or used the existing aligned copy primitive for disjoint 4 KiB pages. Over sixteen VMs per platform, fourth-launch medians were 361.44 ms for the control, 369.23 ms for the combined operations, 371.27 ms for the aligned copy and 215.60 ms for preloaded Apple. Each browser launch used a new profile, returned 42 and exited successfully. [Individual timings, footprint measurements and native counters](warm-page-clearing.csv).

## Current Soma guest and the private library backing experiment

The December 4 repeat used the same ungoogled Chromium 156.0.8078.79 arm64 binary in all four configurations on an M4 Pro. Each trial started a new one-vCPU, 4 GiB VM and a new browser profile. The release kernel was built from browser `89eeae5` and Kykeon `22cf224`. The HVF experiment at `c5de9d0` used its matching tender and aligned read-only archive. It can back large, suitably aligned guest reads directly with private host file mappings. The experiment passed the private mapping/write-isolation tests, runtime and exec tests in both archive modes, and the browser compatibility suite.

| Platform | JavaScript exit (ms) | Peak VM footprint (MiB) | Verified screenshot (ms) | Peak VM footprint (MiB) |
|---|---:|---:|---:|---:|
| Solo5 release | 384.50 | 572.05 | 370.25 | 628.85 |
| Solo5 experimental private backing | 380.65 | 440.90 | 406.00 | 481.10 |
| Apple Container, fresh | 735.00 | 673.10 | 704.05 | 685.40 |
| Apple Container, preloaded | 328.10 | 962.70 | 333.75 | 990.15 |

Each timing is the median over all 24 platform orders. Six additional trials measured the VM process's lifetime peak physical footprint as reported by macOS. The headless workload computed 42 and exited successfully. The screenshot workload timed Xvfb and Chromium startup through pixel verification of both digits. Preloaded Apple read the browser and dependencies before the guest timer started. Host filesystem caches were available to all guests. All 240 launches passed. Private backing reduced peak memory by 23% on both workloads. The screenshot took 9.7% longer on that branch, so the default continues to use the release mapping path.

The complete host command, including VM boot, any guest preloading and teardown, took a median of **623.30 ms** for Solo5 headless JavaScript, **1,533.30 ms** for fresh Apple and **1,636.10 ms** for preloaded Apple. For the verified screenshot those times were **624.55**, **1,546.80** and **1,672.45 ms** respectively. This separate batch ran all six release-platform orders twice per workload. All 72 launches passed.

### How much does mapping the libraries cost?

A separate static probe mapped five libraries totaling 9,971,840 bytes using fixed, private, executable mappings at 16 KiB-aligned addresses. It timed the mapping calls and the first read of one byte per 4 KiB page. It then repeated the mappings and read one byte per 16 KiB. The mapping time excludes opening and closing files, reserving the address range, and unmapping. Every launch matched the archive-derived content checksums. The Linux guest preloaded the libraries before running the probe.

| Median for five libraries (ms) | Solo5 release | Solo5 private backing | Preloaded Apple |
|---|---:|---:|---:|
| Map, first pass | 1.409 | 0.230 | 0.006 |
| Read every page | 0.006 | 0.798 | 1.043 |
| Map, second pass | 0.294 | 0.206 | 0.005 |
| Read every fourth page | 0.001 | 0.667 | 0.154 |

All six platform orders ran twice. The release paid most of the first-pass cost during mapping, while private backing moved much of that work to first access. The sparse pass always ran second and benefited from earlier accesses. This isolates a real cost difference, but five libraries account for only a small part of Chromium startup. [Browser, whole-command and library mapping trials](coarse-private-comparison.csv).

### How long Chromium children keep their fork snapshots

Across eight checked runs per workload, the snapshot walker created a median 25,312 new immutable 4 KiB frames before DOM output and 22,229 before screenshot verification. Three headless children and six screenshot children entered exec and subsequently issued another syscall in the installed image. The snapshot walker spent 7.40 and 10.64 ms, respectively, constructing snapshots for these children alone.

| Median per launch | Headless JavaScript | Verified screenshot |
|---|---:|---:|
| Snapshotted children | 12 | 14 |
| Total synchronous snapshot time (ms) | 23.16 | 22.35 |
| Children that exec'd, or exited within 100 syscalls | 6 | 9 |
| Snapshot time for those children (ms) | 14.84 | 17.81 |
| New frames for those children | 18,252 | 18,617 |

The guest diagnostic recorded the parent and child global PIDs and the time immediately around the snapshot walker. For each child it recorded the first successful exec or process exit observed before the workload result. Exec timing stops at syscall entry and is accepted after a successful return or guest context replacement followed by another syscall. An exit observation is an exit-group call or a last-thread exit call. The 100-call cutoff applies only to exits. The counters exclude work outside the walker and do not establish which pages the child read.

A second diagnostic retained a copy of recently created frame contents outside the frame pool. It used 8,192 slots indexed by source address and compared all 4 KiB on an address match. Across eight further runs per workload, a median **9,344 headless copies (36.9%)** and **11,821 screenshot copies (53.2%)** matched the previous copy from that address. The measurement includes only pages for which the release was about to create a new immutable frame after its live-frame lookup. The extra diagnostic copies affect timings, so the table uses the first diagnostic. [Per-child timings, outcomes and content matches](fork-child-lifetime.csv).

#### Retaining immutable frames after a child releases them

A 4,096-entry FIFO kept recently released immutable frames in the guest's existing content index. Reusing a frame still required checking its complete contents. On frame allocation pressure the candidate dropped the cache's references and retried. There were at most 16 MiB of cached page contents, plus metadata and possible unused space in partially occupied slabs.

In eight diagnostic runs per workload, new 4 KiB frame copies fell from 25,312 to 11,334 for headless JavaScript and from 22,229 to 8,217 for screenshots. Median synchronous snapshot time was 23.16 versus 23.99 ms headless and 22.35 versus 22.85 ms for screenshots. Reducing the number of newly populated frames by 55% and 63% still left the cost of looking up, checking and mapping pages.

| Four-way repeat | Solo5 release | Retained frames | Fresh Apple | Preloaded Apple |
|---|---:|---:|---:|---:|
| JavaScript to verified exit (ms) | 389.90 | 387.80 | 799.50 | 336.80 |
| JavaScript peak VM footprint (MiB) | 571.80 | 585.15 | 672.60 | 962.90 |
| Verified screenshot (ms) | 366.20 | 377.95 | 748.20 | 341.65 |
| Screenshot peak VM footprint (MiB) | 642.10 | 644.40 | 687.35 | 990.35 |

Each workload ran all 24 platform orders and six separate memory rounds. All 240 browser launches passed. The pilot had likewise shown a small decrease in headless time (380.20 to 377.50 ms) and a screenshot increase (362.20 to 372.15 ms). Fixed and PIE exec, runtime and two-generation snapshot tests passed in both archive modes, along with all eight browser compatibility cases. [Four-way results, allocation counts and constrained frame-pool controls](retired-snapshot-cache.csv).

**Source-address lookup.** A second candidate indexed 4,096 retained copies by the source page number and checked all 4 KiB before reuse. Its screenshot median improved in the pilot (401.20 to 375.90 ms) and regressed in the independent repeat (370.45 to 381.30 ms). Headless time went from 395.75 to 398.30 ms in the repeat. Its peak footprints were 583.90 and 638.05 MiB versus 570.45 and 628.50 MiB on the release. The repeat used 18 timings and four additional memory trials per workload. The same data file includes an independent build of the FIFO branch at `1d19f01`. All 312 launches in those three comparisons passed. [Per-launch comparisons](snapshot-cache-variants.csv).

**Frame-pool pressure.** Diagnostic kernels restricted the backing allocator to 16 or 24 two-MiB chunks. Each checked eight synchronized forks while varying the parent's dirty pages from 512 to 3,584 in steps of 256. At 24 chunks the largest passing case dropped from 3,328 pages on the release to 2,304 with FIFO retention. At 16 chunks it dropped from 1,792 to 1,280. Purging cached holds on an exhausted allocation recovered some capacity, but still allowed active frames to occupy more slabs. A revised allocator reuses a cache-only slot before growing the slab pool. In two passes at each size it matched every release pass and failure at both limits. These limits constrain a diagnostic's backing allocator rather than configured VM RAM. [All constrained allocator outcomes](snapshot-cache-pressure.csv).

In a 90-launch pilot the slot-recycling prototype took 394.80 ms for JavaScript and 384.05 ms for screenshots versus 395.15 and 379.95 ms on the release. Peak footprints were 583.60 and 635.60 MiB versus 572.20 and 641.30 MiB. Preloaded Apple took 348.50 and 355.45 ms. The experimental branch at `eb28eb0` contains the pressure correction. Its independently linked image passed the runtime and both exec checks under normal and forced block extents, the two-generation private-write checks, and all eight browser compatibility cases. The pilot timed the development image; the committed branch tidies the eviction conditional and has a different binary digest. [Slot-recycling pilot](recycled-snapshot-slots.csv).

### Fork time by mapping size and dirty-page density

In eight balanced trials per cell, the same statically linked arm64 binary measured eight sequential forks inside a user/PID namespace. It varied the number of 4 KiB pages in one private anonymous mapping and wrote one word per selected page before each fork. Each trial used a fresh one-vCPU, 4 GiB VM. Both guests verified the child's inherited contents, wrote every page in the child, and checked the parent's values after the child exited.

| Pages mapped | Pages dirtied by parent | Solo5 fork return (ms) | Apple fork return (ms) | Solo5 through child exit (ms) | Apple through child exit (ms) |
|---:|---:|---:|---:|---:|---:|
| 1 | 1 | 1.025 | 0.085 | 1.537 | 0.183 |
| 256 | 256 | 1.772 | 0.115 | 6.963 | 3.256 |
| 4,096 | 256 | 11.299 | 0.184 | 64.039 | 32.818 |
| 4,096 | 4,096 | 16.518 | 0.538 | 74.441 | 57.160 |

Each duration sums the eight intervals in one VM, then takes the median across VMs. Fork return ends when the calling parent resumes. The longer interval includes parent writes, child verification and writes, synchronization and wait. It ends before the parent's final verification. With the same 256 parent-dirtied pages, spreading them across 16 MiB instead of 1 MiB added 9.53 ms to Solo5 fork return and 0.07 ms to Apple. The larger case also changes address spacing and the costs paid by child accesses across rounds. These results quantify sensitivity to mapping extent without attributing the difference to a single kernel routine. Build the [probe](fork-private.c) with `-DFORK_PAGES=4096 -DDIRTY_STRIDE=16` for the sparse case. [Per-launch measurements](fork-scaling.csv).

#### Grouping consecutive zero pages

Experiment `d80698c` walks adjacent writable identity-mapped pages in one leaf table, retaining the permissions and a separate record for each child page. Before reusing the immutable zero frame it checks every byte. File-origin pages and exceptional mappings keep their existing handling. In six instrumented launches per workload the median number of pages handled in groups was 26,825 before the headless DOM result and 31,228 before pixel verification. The median number handled individually was still 14,340 and 14,347 respectively. The counters measure visits across forks.

| Workload | Release | Grouped zero pages | Preloaded Apple |
|---|---:|---:|---:|
| Headless JavaScript (ms) | 390.35 | 390.10 | 351.70 |
| Headless peak VM footprint (MiB) | 569.6 | 570.8 | 962.5 |
| Verified screenshot (ms) | 380.70 | 421.40 | 364.50 |
| Screenshot peak VM footprint (MiB) | 624.8 | 657.1 | 989.9 |

All 90 browser launches passed. Each timing uses 12 fresh VMs and each peak uses three additional VMs. In the separate 16 MiB fork probe (eight VMs per cell), grouping changed the eight-fork return interval from 16.22 to 16.08 ms for fully dirtied pages and from 11.05 to 11.13 ms for the sparse case. This change reduces repeated metadata lookups but still requires inspecting untracked writable page contents. It remains experimental. Runtime and exec tests passed in both archive modes. The complete eight-case compatibility suite also passed on repeat. [Browser medians' source data and page counts](zero-band-startup.csv) and [paired fork trials](fork-zero-band.csv).

### Fork snapshot metadata and timer arithmetic

A matched fork probe populated 4,096 private pages (16 MiB) in a user/PID namespace. For each of eight forks it timed the call through return in the parent. Outside that interval, a pipe ordered parent and child writes, and both checked every page. Over 12 fresh VMs per platform, the sum of the eight intervals was **16.89 ms on the Solo5 release, 15.34 ms with inline snapshot records, and 0.55 ms on Apple Container**. The parent can pay for some child scheduling before it resumes. The measurement excludes the subsequent page writes and waiting for child exit. An earlier build of the probe measured 17.30, 15.36 and 0.56 ms. Compiling the [probe](fork-private.c) with `zig cc -target aarch64-linux-musl -O2 -static` produces the same executable for both guests.

Experimental commit `ca53f2c` stores 512 page records alongside each 2 MiB snapshot slab. The occupied bitmap tracks live records, and releasing the slab frees its storage. This removes a malloc/free pair per new immutable page. The runtime, fixed and PIE exec probes and the two-generation snapshot check passed with both archive modes. All eight browser compatibility cases passed.

| Repeat comparison | Solo5 release | Inline records | Preloaded Apple |
|---|---:|---:|---:|
| Headless JavaScript (ms) | 402.75 | 401.85 | 355.05 |
| Headless peak footprint (MiB) | 572.35 | 572.15 | 962.60 |
| Verified screenshot (ms) | 371.70 | 385.95 | 352.75 |
| Screenshot peak footprint (MiB) | 655.95 | 639.75 | 990.75 |

The first batch used 12 timings and three separate memory runs per case. Screenshots took 386.50 ms on the release and 367.10 ms with inline records. In the repeat above (24 timings and six memory runs), the screenshot timing changed direction. Both batches used one vCPU, 4 GiB, and verified the DOM result or frame pixels on every launch. Inline records remain experimental. The consistent fork saving was roughly 0.2 ms per fork in this workload. Closing the startup gap requires addressing more than record allocation.

A separate change specialized tick conversion for the observed 24 MHz counter. The formula gives the same nanoseconds as the general conversion, including after unsigned result wrap. Across 16 launches per build, 100,000 validated coarse-clock reads took 5.219 ms on the release and 5.244 ms with specialization. The browser pilot likewise showed no speed gain. The release retains the general conversion. [All 480 timing and footprint observations](clock-and-snapshot-allocation.csv).

**Fork compatibility finding.** An additional probe launched directly from the initial guest process failed its private-memory check after an ordinary musl fork. The namespace probe above passed. A trial routing change also failed the existing high-address replacement-mapping regression. The trial was discarded. The namespace timings characterize the browser's snapshot path. The initial process still has a separate fork correctness issue.

## Coarse monotonic reads through the vDSO

Release `89eeae5` lets applications read CLOCK_MONOTONIC_COARSE from the same virtual counter that Kykeon uses for its monotonic clock. The existing scheduling deadline still returns control to the kernel during a tight polling loop. The runtime suite brackets each clock read with direct system calls and checks that a second thread wakes while the first polls either clock. It passed with both archive modes, as did the static and PIE exec checks. All eight browser compatibility cases passed.

Across 12 balanced launches per platform, 100,000 reads took 88.562 ms on the preceding Solo5 release, 5.343 ms on the updated release, and 0.185 ms on Apple Container. In six instrumented browser launches per workload, median coarse-clock syscalls fell from 495 to zero before headless exit and from 639.5 to zero before screenshot probe exit. These counts exclude reads completed entirely inside the vDSO.

| Median | Previous Solo5 | Updated Solo5 | Fresh Apple | Preloaded Apple |
|---|---:|---:|---:|---:|
| Headless JavaScript (ms) | 382.30 | 382.65 | 733.50 | 325.15 |
| Headless peak VM footprint (MiB) | 570.70 | 571.40 | 672.65 | 962.85 |
| Verified screenshot (ms) | 378.05 | 367.15 | 695.05 | 324.00 |
| Screenshot peak VM footprint (MiB) | 620.60 | 621.00 | 687.05 | 990.60 |

The release comparison used all 24 platform orders per workload and six additional rounds for peak footprint. The two Solo5 kernels used identical disk images. The initial 12-timing pilot measured 382.75 versus 357.15 ms for screenshots and 379.15 versus 378.40 ms for headless JavaScript. Screenshot medians improved in both batches, with a smaller improvement in the repeat. Host memory measures the VM process’s lifetime peak. In-guest timing excludes boot and Apple preloading. All 330 uninstrumented browser launches passed the DOM or X11 pixel check. [Per-launch results](coarse-clock.csv).

### CPU accounting while a guest task runs

A diagnostic on the coarse-clock release tracked the currently executing guest thread across synchronous scheduler scopes. On a switch it charged the elapsed interval to the outgoing thread and its process, restoring the previous owner on return. In six launches the 80 ms sleep advanced the diagnostic thread CPU clock by a median 0.036 ms. The arithmetic loop advanced it by 26.775 ms over 26.777 ms elapsed. The same Linux probes reported 0.012 ms and 23.359 ms of thread time. A separate worker, join, fork and exec probe passed on both platforms in six launches each. It checked that the joining thread accrued little CPU time while its worker ran, the process retained the worker’s time, the child's clock started anew, and exec preserved its elapsed process CPU time.

Over 12 browser timings per case, the diagnostic changed headless startup from 382.55 to 386.75 ms and screenshot startup from 382.55 to 366.95 ms. Across three footprint trials its screenshot peak rose from 631.0 to 656.4 MiB. The diagnostic used per-ID tables over the lifetime of each short VM and charged wall time inside active scopes, including any host descheduling during a scope. It established sensitivity to the reported CPU clocks without demonstrating a repeatable browser speedup. The release keeps its current CPU-clock implementation. [Clock and application trials](cpu-clock-accounting.csv).

### Shared-library residency at the verified screenshot

At the first verified X11 frame on Apple Container, the observer read Linux smaps for nine Chromium processes, two Crashpad handlers and Xvfb. It selected private, readable, nonwritable mappings of shared-library files. Across six preloaded guests, the Chromium processes mapped 278.05 MiB in total, of which 69.69 MiB (25.1%) was resident at the median. Six fresh guests had 67.52 MiB resident over the same mapped size. Each process's mapping contributes separately to both figures, including pages shared with another process. Residency is a snapshot of Linux page-table state, and can include prefetched pages. It does not quantify unique physical memory or prove which bytes Solo5 could skip. The observation followed pixel verification and is outside the startup comparisons. [Per-library mapping sizes and residency](linux-library-residency.csv).

## Single-pass pathname normalization

Kykeon `22cf224` filters and resolves pathname components in one traversal. A machine-checked equivalence proof covers arbitrary paths, current directories and results from the native splitter. In a native differential test of 10,000 generated path pairs, the normalizer allocated 1,110 versus 1,607 bytes per path on average. The existing VFS path suite passed all 145,368 comparison cases in both native and bytecode builds in an isolated Dune project using the production modules and repository test adapters.

In six instrumented launches per build and workload, the median summed time in normalization fell from 2.02 to 1.84 ms for headless JavaScript and from 2.16 to 1.91 ms for screenshots. Those totals include a clock read on each side of the normalization call. A separate guest microbenchmark of 8,192 file status queries took 24.83 versus 24.52 ms before and after the change. A further prototype reused already-filtered list tails and took 25.20 versus 25.80 ms for its control. Its screenshot median rose from 378.00 to 408.05 ms in the pilot. Only the single-pass change was included in Kykeon.

| Release comparison | Previous Solo5 | Single-pass Solo5 | Preloaded Apple |
|---|---:|---:|---:|
| Headless JavaScript (ms) | 393.00 | 389.20 | 331.10 |
| Headless peak footprint (MiB) | 571.10 | 571.30 | 962.65 |
| Verified screenshot (ms) | 387.75 | 381.55 | 330.05 |
| Screenshot peak footprint (MiB) | 624.25 | 625.00 | 989.95 |

The standard kernel build and the experimental link produced identical image bytes. The default launcher returned 42 and exited successfully. Runtime and both exec checks passed with the normal archive and forced block extents. The eight cross-platform browser compatibility cases passed. The table uses 24 interleaved timings and six separate host VM lifetime peak footprint measurements per cell. One screenshot round overlapped a launcher smoke test. All three platforms repeated that round in the original order. The CSV labels the superseded round `overlap-round`. In the initial 12-timing batch, headless startup moved from 384.20 to 389.05 ms and screenshot startup from 372.35 to 371.10 ms. The consistent benefit is lower normalization cost. Browser timing differences across these batches exceed the measured saving inside normalization. [All normalization trials](path-normalization.csv).

### Guest libc memory primitives

Solo5 and Apple Container loaded identical Debian arm64 libc bytes (SHA-256 `8ca3645e66bacafe8f1f0d3a1919ec2b1f3931ec99015beec432a88ec5a4704e`). A dynamic guest probe resolved seven functions by name. Six had matching offsets on both platforms, including memcpy and memmove. The release guest selected memset at offset 0xa3d00 and Linux selected 0xa4240. Disassembly showed that the former checks DCZID_EL0 on large zero fills. The release read 20 (zero by address prohibited, 64-byte block size), whereas Linux read 4 (64-byte block size, permitted).

The experimental kernel enables SCTLR_EL1.DZE for guest applications. Its probe read 4 and selected the same memset as Linux. Each cell below is the median of 12 guest launches. A probe filled 32 MiB by repeatedly walking a 1 MiB unaligned buffer, calling the selected libc implementation, and verified every byte and both guard bytes after timing.

| Fill and bytes per call | Solo5 release | Solo5 with DZE | Apple Container |
|---|---:|---:|---:|
| Zero, 256 bytes | 0.566 ms | 0.648 ms | 0.612 ms |
| Zero, 4 KiB | 0.627 ms | 0.275 ms | 0.282 ms |
| Zero, 64 KiB | 0.341 ms | 0.174 ms | 0.175 ms |
| 0xa5, 4 KiB | 0.611 ms | 0.605 ms | 0.467 ms |

In the 24-timing repeat, enabling DZE moved verified headless startup from 384.90 to 385.40 ms and screenshot startup from 366.75 to 376.90 ms. Respective VM footprint medians were 571.15 versus 570.85 MiB and 633.50 versus 628.60 MiB across six separate launches. Preloaded Apple measured 325.45 ms / 962.60 MiB headless and 326.90 ms / 989.45 MiB for the screenshot. The 12-timing pilot also favored the existing release on both workloads. The direct instruction test verified the zeroed block in a child's private file mapping and the preserved parent and file contents. The experimental and standard builds had byte-identical loadable ELF segments. The standard build passed the runtime and exec suites in both archive modes, including an archive-backed fork check, and all eight browser compatibility cases. The feature remains on local branch `experiment/el0-cache-zero` at `2e1a9be`. [Memory primitive and browser measurements](guest-memory-primitives.csv).

### CPU time reported during sleep

A static arm64 probe compared monotonic, process CPU and thread CPU clocks across an 80 ms sleep and an arithmetic loop. In six paired launches, the Solo5 sleep took 82.09 ms and advanced both CPU clocks by 82.09 ms at the median. Linux slept for 90.10 ms and reported 0.011 ms of process time and 0.012 ms of thread time. During the busy loop, median thread times were 27.24 ms on Solo5 and 23.31 ms on Linux. Kykeon's clock_gettime policy routes CPU clock IDs to the monotonic provider.

Six verified browser launches per workload on the single-pass kernel recorded a median 256 thread CPU clock syscalls before the primary process exited in headless mode and 11 in the screenshot workload. Neither workload issued a process CPU clock syscall with clock ID 2. The clock discrepancy affects attribution of browser CPU time. Its effect on startup latency remains unmeasured. [Clock probe and browser syscall counts](guest-cpu-clocks.csv).

## Current Soma release compared with fresh and preloaded Apple Container

On December 4 the release guest at `d8ce121`, built with Kykeon `bc4552c`, ran the same arm64 ungoogled Chromium 156.0.8078.79 binary as Apple Container 0.1.0. The kernel image under test had SHA-256 `dba3e2d1e4224993e4348d8a0095f26a788c2a9101ea111f807cd1f9c25f1cc1`. The host was an Apple M4 Pro. Each launch used one vCPU, 4 GiB configured, a fresh guest and a fresh browser profile. Preloaded Apple read the browser and its dependencies inside that guest before starting the guest timer. Host filesystem caches remained available throughout.

| Workload | Platform | In-guest startup (ms) | Peak VM footprint (MiB) | Whole host command (ms) |
|---|---|---:|---:|---:|
| Headless JavaScript | Solo5 | 402.30 | 571.55 | 669.40 |
| Headless JavaScript | Apple fresh | 778.10 | 672.60 | 1,570.70 |
| Headless JavaScript | Apple preloaded | 340.50 | 962.70 | 1,681.45 |
| Verified screenshot | Solo5 | 422.35 | 632.00 | 664.70 |
| Verified screenshot | Apple fresh | 747.55 | 686.60 | 1,618.45 |
| Verified screenshot | Apple preloaded | 335.30 | 988.95 | 1,761.55 |

Solo5 used 48.3% less in-guest time for JavaScript and 43.5% less for the screenshot than fresh Apple. Preloaded Apple completed these guest intervals sooner, with Solo5 taking 18.1% and 26.0% longer respectively. Screenshot timing on Solo5 had an interquartile range of 380.7–506.8 ms.

Each cell is a median. The primary batch used all six platform orders four times for startup timing and once more for separate memory runs. Headless startup ends at successful browser exit after the local page computes 42. Solo5 times guest process completion and Linux includes its namespace and user setup. Both leave `DISPLAY` unset. The headful probe uses the same guest monotonic clock boundaries on each platform, starting before Xvfb launch and ending when X11 pixel readback recognizes both digits.

The host-command batch used all six orders twice. It times the complete launcher command through exit, including VM startup, Apple preloading where enabled, and teardown. All images were already built locally. This interval measures a one-shot invocation. The memory figure is the host VM process’s lifetime peak physical footprint, including boot and preloading. Every one of the 252 launches passed its workload check. [Per-launch timings and footprint samples](soma-release-current.csv).

## Headless startup with the launcher's display environment

The regular Solo5 calculator launcher leaves `DISPLAY` unset. Earlier headless comparisons derived from the Xvfb memory harness passed `DISPLAY=:0` on both platforms without starting an X server. Use this table for headless startup. Screenshots still run against a live Xvfb display. The new four-way batch ran every platform order once for 24 timings and six separate memory measurements per case. Each launch used a fresh VM and browser profile with one vCPU, 4 GiB configured, and the same Chromium binary and headless flags.

| Platform | Verified headless DOM (ms) | Peak host VM process footprint (MiB) |
|---|---:|---:|
| Release | 401.00 | 571.75 |
| Private backing | 394.00 | 441.35 |
| Fresh Apple | 790.25 | 672.85 |
| Preloaded Apple | 352.40 | 962.85 |

All 120 launches returned 42, exited successfully and logged zero GPU-process initialization exits. In a separate 120-launch comparison toggling only the display environment, the private-backing guest with `DISPLAY=:0` took 384.15 ms and peaked at 400.80 MiB, versus 399.10 ms and 439.60 MiB unset. Preloaded Apple measured 356.00 ms and 960.60 MiB versus 352.35 ms and 962.60 MiB respectively. Advertising the absent display produced two to four logged GPU initialization exits on Solo5 and three to five on Apple. This was a different execution path, materially affecting Solo5 memory measurements.

With the absent display still configured, passing `--disable-gpu` or selecting ANGLE SwiftShader explicitly failed to remove the initialization exits. Neither flag improved both platforms’ startup time. With the display unset, both platforms returned the expected green pixel in a separate WebGL 2 readback under the default settings. These controls preserve the regular headless launch configuration. [Display controls, per-launch outcomes and GPU exit counts](headless-display-controls.csv).

The same [DOM timing probe](#headless-navigation-dom-output-and-exit) ran another 24 times per platform with the display unset. The clock starts immediately before exec and stops after successful browser exit. Independently computed phase medians follow.

| Median interval (ms) | Solo5 release | Private backing | Preloaded Apple |
|---|---:|---:|---:|
| Exec to navigation origin | 346.23 | 342.41 | 280.34 |
| Navigation origin to local JS result | 11.30 | 11.05 | 9.30 |
| Local result to observed DOM output | 25.31 | 25.49 | 16.84 |
| Observed output to exit | 17.95 | 17.67 | 39.54 |
| Whole run | 404.34 | 397.07 | 347.41 |

The private-backing guest reached navigation 62.07 ms later than preloaded Apple, then exited 21.87 ms sooner after emitting the result. The largest observed difference precedes navigation. All 72 launches passed. [Launch-aligned phase timings](headless-clean-phases.csv).

### Release rebuilt with archived directory timestamps

A standard Soma verification, extraction and release kernel build included Kykeon `bc4552c`. The rebuilt kernel is the local browser image. The regular launcher returned 42 and exited successfully. The runtime, fixed executable and PIE executable checks passed in both archive modes. Kykeon's directory metadata proof passed. Its archive differential suite ran in an isolated Dune project with the repository's VFS path adapter, passing 8,692 comparison cases and five lifetime cases in each of native and bytecode builds. Direct invocation of the test from the full checkout encountered unrelated unbound runtime modules before reaching the suite.

| Batch | Workload | Rebuilt Solo5 (ms / MiB) | Previous Solo5 (ms / MiB) | Preloaded Apple (ms / MiB) |
|---|---|---:|---:|---:|
| Initial | Headless | 405.80 / 569.10 | 407.85 / 571.90 | 351.65 / 962.50 |
| Initial | Verified screenshot | 460.05 / 624.60 | 400.20 / 617.60 | 347.85 / 989.00 |
| Repeat | Verified screenshot | 378.00 / 634.40 | 389.60 / 640.00 | 352.90 / 990.75 |

The initial batch used 12 timings and three separate peak measurements per case. The screenshot repeat used 24 and six. A final two-way comparison rebuilt the previous archive policy with the same current Soma compiler and guest sources. The timestamp fix took 384.75 ms / 624.70 MiB versus 394.05 ms / 630.80 MiB for this control. The direction of the screenshot change varied between batches. The reason to retain this fix is that booting the same archive preserves its explicit directory modification times. [All 240 comparison launches](archive-directory-release.csv).

### Helper startup and filesystem callback reuse

The same static guest timer launched each helper with `--version` and waited for a successful exit. All 72 launches printed the expected version. Each entry is the median of 12 fresh guests with the headless launcher's display environment.

| Executable | Solo5 release | Solo5 private backing | Preloaded Apple |
|---|---:|---:|---:|
| Chromium | 26.05 ms | 19.45 ms | 11.70 ms |
| Crashpad handler | 2.30 ms | 1.60 ms | 0.40 ms |

The standalone Crashpad launch cost 1.90 ms more on the release. An attempted full-browser control using `--disable-crashpad-for-testing` hit a file-descriptor ownership failure in preloaded Apple and timed out. Those measurements cannot isolate the handler's contribution to browser startup.

Two verified Soma guest builds compared constructing VFS operation records on each call with sharing the immutable records. In eight guest launches per build, 8,192 reads took 9.79 versus 9.68 ms, and 8,192 file status queries took 25.38 versus 25.14 ms. The statistic takes the median of three timed repetitions after one warm-up per guest, then the median across guests. Across four instrumented browser runs per build, cumulative managed allocation through the primary browser’s exit was 1,285.3 versus 1,275.3 MiB. In 12 uninstrumented browser timings per build, headless startup took 399.15 versus 399.60 ms, and screenshot startup took 378.80 versus 377.90 ms. This experiment showed less work in the isolated filesystem operations and no clear browser startup gain. The release retains the existing Soma implementation. [Helper and filesystem measurements](helper-exec-vfs.csv).

## Earlier release comparison with an inherited headless display setting

On December 4, a four-way run on an Apple M4 Pro compared the release at `be0bd04` and the private-backing branch at `2636dce` with fresh and preloaded Apple Container guests. Every launch started a new VM and browser profile. Each guest had one vCPU and 4 GiB configured and ran the same arm64 Chromium 156.0.8078.79 binary. Each workload used all 24 platform orders once for timing and six additional rounds for host memory measurements. All 240 launches passed.

| Platform | Headless JavaScript (ms) | Headless peak (MiB) | Verified screenshot (ms) | Screenshot peak (MiB) |
|---|---:|---:|---:|---:|
| Solo5 release | 398.75 | 529.95 | 407.25 | 622.50 |
| Solo5 private backing | 394.95 | 401.80 | 381.35 | 496.45 |
| Apple fresh | 789.20 | 657.75 | 771.80 | 687.30 |
| Apple preloaded | 358.60 | 960.30 | 354.45 | 990.70 |

The JavaScript fixture required a DOM result of 42 and a successful process exit. Screenshot timing includes Xvfb startup and X11 readback of the rendered result. Both intervals exclude VM boot. Preloaded Apple read browser dependencies before timing. Peak memory includes boot and preloading and covers the host VM process. Host filesystem caches remained available throughout. The [common exec-timer control](#timing-chromium-with-the-same-executable-in-both-guests) checks the headless result using identical guest timing boundaries. [Individual measurements](soma-platform-repeat.csv).

## December 4 remeasurement of the Soma guest

Browser revision `4fb41f7` used the standard guest kernel from the [nonblocking epoll comparison](#nonblocking-epoll-on-the-soma-guest). The guest policy is written in Soma. All platforms ran the same pinned arm64 ungoogled Chromium 156 binary on an M4 Pro with one vCPU and 4 GiB configured per VM.

| Workload | Metric (median) | Kykeon/Solo5 | Fresh Apple Container | Preloaded Apple Container |
|---|---|---:|---:|---:|
| Headless JavaScript | Startup (ms) | 368.7 | 730.7 | 329.3 |
| Headless JavaScript | Peak footprint (MiB) | 527.3 | 657.9 | 960.5 |
| Verified Xvfb screenshot | Startup (ms) | 364.4 | 697.2 | 323.4 |
| Verified Xvfb screenshot | Peak footprint (MiB) | 631.4 | 688.0 | 989.9 |

Every launch used a fresh VM and browser profile. The preloaded Apple guest read browser and library files before the timer started. Host file caches remained available to all platforms. The headless check required a successful exit and a DOM containing `<output>42</output>`. Solo5 timed guest process completion and Linux timed the namespace setup and browser command. The screenshot check used the same in-guest timer on both platforms from display launch through X11 readback of the digits 42. Startup excludes VM boot. Footprint is the host VM process’s lifetime peak physical footprint, including boot and any preload. Separate helper processes are outside that metric.

The three-way batch cycled through every launch order, collecting 24 timings and six separate footprint measurements per platform and workload. Against fresh Linux, Solo5 took 49.5% less time for JavaScript and 47.7% less for the screenshot. Against preloaded Linux, Solo5 took 12.0% and 12.7% longer and used 45.1% and 36.2% less peak memory, respectively.

An independent two-way batch at the same sample sizes measured 362.4 versus 329.1 ms for headless JavaScript and 370.0 versus 320.7 ms for the screenshot (Solo5 versus preloaded Apple). The corresponding footprints were 532.2 versus 960.2 MiB and 617.7 versus 989.6 MiB. All 300 launches passed. The CSV identifies the three-way batch as `cache` and the two-way batch as `repeat`. [Raw measurements](soma-dec4-startup.csv).

### Private-page snapshot and copy-loop experiment

Three instrumented launches per workload measured time inside the guest fork routines up to the JavaScript result or verified frame. Summed within each launch, the median time preserving private pages was 27.7 ms for JavaScript and 21.7 ms for the screenshot. The address-space copy routine took 2.7 and 2.2 ms, respectively. These measurements cover guest work inside fork. They do not establish how much of the difference from Linux comes from fork.

An experimental 128-byte AArch64 copy loop passed byte-for-byte checks at 23 sizes with all 32 tested source and destination offsets. In 12 interleaved startup timings per case it shortened JavaScript by 3.7 ms and the screenshot by 6.7 ms against the release’s 64-byte loop. In the independent 24-timing comparison, JavaScript improved by 2.2 ms, but screenshot startup rose from 370.0 to 385.5 ms. Screenshot peak footprints were 624.2 MiB for the release and 628.7 MiB for the experiment across six separate footprint trials. The release retains the 64-byte copy loop. All 252 browser launches passed. [Copy-loop trials](soma-bulk-copy.csv).

### Major-heap settings and archive-copy costs

The release’s OCaml major-heap `space_overhead` is 300. A four-way comparison ran all 24 platform orders per workload and measured peak footprint in six additional launches per case. The nursery size remained 16 MiB. Times and footprints below are medians.

| Workload and metric | Release (300) | 100 | 900 | Preloaded Apple |
|---|---:|---:|---:|---:|
| JavaScript, ms | 370.9 | 375.4 | 366.9 | 341.2 |
| JavaScript, MiB | 530.5 | 528.6 | 533.7 | 960.2 |
| Screenshot, ms | 393.6 | 395.6 | 424.9 | 331.4 |
| Screenshot, MiB | 631.7 | 602.8 | 655.4 | 990.1 |

In three diagnostic runs per workload, 20 ms counter snapshots captured large memory operations (at least 4 KiB) by native caller. The last sample before the result and the last one before process launch bound the estimate to the sampling interval. Copying block-device data into guest memory in `lx_poke_ba` accounted for 29.0 ms and 231.3 MiB in headless startup and 31.3 ms and 260.9 MiB for the screenshot. Populating immutable fork frames accounted for another 7.2 and 4.7 ms, respectively. These are within-guest costs and do not measure the corresponding Linux operations.

A second diagnostic timed individual archive copies between launch and result, recording file offsets against the matching guest tar. The Chromium executable accounted for 48.23 MiB over eight copies in each workload. The copies covered the two writable ELF load segments four times each. Headless startup spent 6.29 ms on those copies and the screenshot spent 6.06 ms. Each workload also copied the 20.13 MiB resource pack once (3.29 / 3.24 ms) and the 10.32 MiB ICU data file once (1.86 / 1.83 ms). All 12 diagnostic launches verified the expected result.

A prototype used AArch64 non-temporal store pairs for copies of at least 128 KiB. In 12 balanced timing trials per case it took 361.7 ms for JavaScript and 368.7 ms for the screenshot, against 364.6 and 365.1 ms for the release. The release retains its current store and heap settings. All 312 uninstrumented launches passed. [Timing and footprint trials](soma-heap-and-copy.csv).

### Chromium’s writable ELF pages at fork

Across three headless and three screenshot launches, a guest probe walked each observed Chromium parent’s existing page tables at fork and compared every complete file-backed 4 KiB page in its two writable ELF load segments against the corresponding bytes of the immutable archive. The probe used the pointer and load bias from the parent’s registered executable mapping. All 69 fork observations had a backing for every compared page. The first and last partial pages, zero-filled ELF tail, and forks without a registered Chromium image are outside the measurement.

| Writable segment (file offset) | Full pages per observation | Pages equal to archive | Pages different |
|---|---:|---:|---:|
| `0x1123e2c0` | 2,781 | 7 | 2,774 |
| `0x11d20000` | 304 | 85–86 | 218–219 |

At least 2,992 of 3,085 pages (97.0%) differed in every observation. A fork-time comparison cannot distinguish an untouched page from one rewritten with its original contents. The small number of equal pages limits the immutable backing the guest could retain here after relocation. By contrast, the archive trace showed that the guest copied the complete 1,716,616-byte libc image six times for JavaScript and twelve times for the screenshot, with an additional 20 KiB copy per load. All six launches passed. [Per-fork observations](chromium-writable-fork-pages.csv).

### Copying repeated shared-library loads

Using the archive-read trace, six launches intersected every recorded copy with the complete 4 KiB pages of nonwritable ELF load segments in shared-library files. Headless startup copied 123.71 MiB covering 29.71 MiB of distinct file pages in 78 libraries. The screenshot copied 147.59 MiB covering 32.73 MiB in 88 libraries. These numbers describe file bytes read by the guest. Each process can still apply different mappings and permissions. [Counts by library and trial](library-segment-reads.csv).

A prototype sent archive reads of at least 128 KiB into low physical guest memory through the existing host block-read operation. The host used either its libc copy or the experimental macOS copy-on-write operation for matching 16 KiB source and destination alignment. The aligned archive kept every original member’s contents, type, permissions, owner and link target; padding members aligned file contents. Each row below gives the median of 24 timing and six separate peak-footprint trials for the same release workloads.

| Archive | Copy path | JavaScript (ms / MiB) | Screenshot (ms / MiB) |
|---|---|---:|---:|
| Original, first batch | Guest release | 378.1 / 530.1 | 370.7 / 627.2 |
| Original, first batch | Host libc | 382.7 / 693.1 | 368.7 / 779.3 |
| Original, first batch | Host with copy-on-write | 382.0 / 691.2 | 367.2 / 797.9 |
| First batch | Preloaded Apple | 340.5 / 960.0 | 332.2 / 990.8 |
| Original, second batch | Guest release | 377.2 / 530.9 | 386.4 / 628.6 |
| Aligned, second batch | Guest release | 372.9 / 524.7 | 387.9 / 625.0 |
| Aligned, second batch | Host with copy-on-write | 385.0 / 503.7 | 380.9 / 571.8 |
| Second batch | Preloaded Apple | 341.1 / 960.4 | 330.8 / 989.9 |

Separate host diagnostics recorded successful macOS copy-on-write calls for 183.8 MiB headless and 210.8 MiB headful on the aligned archive. With the original layout they covered only 1.4 and 8.4 MiB. Alignment reduced the footprint of the host-copy prototype substantially. Against the guest path on the same aligned archive it saved 53.2 MiB and 7.0 ms on the screenshot, but added 12.1 ms on JavaScript. All 552 browser comparison launches and eight host diagnostics passed. [Host copy trials](host-archive-copy.csv).

A repeat on the same aligned archives restricted the host path to large, congruently aligned copies starting with a 64-bit little-endian ELF header. This selects initial library loads while leaving resource files and the Chromium executable's writable segments on the guest copy path. JavaScript medians were 374.6 ms / 526.3 MiB for guest copies, 380.8 ms / 499.4 MiB for ELF-only host copies, and 387.0 ms / 508.2 MiB for general host copies. Screenshot medians were 377.0 ms / 632.0 MiB, 395.5 ms / 570.4 MiB, and 402.2 ms / 570.2 MiB, respectively. Preloaded Apple measured 344.3 ms / 960.7 MiB and 335.0 ms / 990.5 MiB. Each case had 24 timings and six footprint trials per workload. All 240 launches passed. The footprint benefit repeated, while the initial screenshot speedup reversed. The release keeps the guest copy path. See batch `elfmach` in the [host copy trials](host-archive-copy.csv).

### Library page alignment and private mapping eligibility

Placing shared-library files of at least 4 KiB on 4 KiB archive boundaries aligned 91 of 91 entries in the headless image and 101 of 101 in the display image, up from 12 and 11. The existing fork snapshot path can install an aligned immutable archive page directly after checking its contents and access bits. In three separate diagnostics per workload and layout, periodic guest counters showed median file-backed translation faults dropping from 1,036 to 25 on JavaScript and from 640 to 70 on the screenshot. These counters cover the last reporting point before the result.

| Batch and metric | Release image | Library-aligned image | Preloaded Apple |
|---|---:|---:|---:|
| Initial JavaScript, ms / MiB | 371.6 / 534.2 | 370.2 / 527.5 | 339.1 / 960.4 |
| Initial screenshot, ms / MiB | 389.4 / 629.0 | 386.9 / 641.4 | 361.2 / 990.1 |
| Repeat JavaScript, ms / MiB | 391.1 / 530.8 | 393.9 / 529.8 | 351.3 / 960.6 |
| Repeat screenshot, ms / MiB | 387.1 / 624.3 | 419.7 / 626.7 | 351.8 / 989.8 |

Each case used 24 timings and six separate footprint trials per workload. The repeat reversed the workload order. A fourth case in the repeat also filled the origin-offset table one contiguous band at a time. It measured 389.3 ms / 532.4 MiB and 399.1 ms / 645.6 MiB for JavaScript and screenshots. A separate 12-round timing comparison of band filling on the original archive recorded 398.3 and 391.5 ms, against 395.3 and 389.2 ms for the release. The release retains the original layout and origin recording. All 492 comparison launches passed. [Timing and footprint trials](library-alignment.csv).

Six syscall-context traces matched 316 archive copies per workload to synchronous private, fixed, read-and-execute file mappings with a live per-process translation root (protection 5, flags `0x812`). These copies totaled 133.63 MiB per launch. Another 316 fixed writable replacements copied 4.60 MiB. The screenshot also had 30.02 MiB of read-and-execute library copies in processes without a private root. [Copy counts, byte counts and times by mmap context](library-mmap-context.csv).

A further six diagnostics examined the aligned source and the current guest page-table entries during the 316 original ELF reads. In every launch, 30,272 complete 4 KiB pages (118.25 MiB) lay inside nonwritable ELF load segments; all had aligned archive backing, accessible normal-memory identity mappings matching the actual copy destination, and empty low snapshot records. The diagnostic read existing page tables without changing mappings. These checks establish initial eligibility. A direct mapping also needs coherent guest-kernel reads, protection changes, private writes, fixed replacements, unmap and fork. All 24 diagnostic launches passed, including the fork counters. [Per-launch eligibility](library-mmap-eligibility.csv).

### Private file backing for guest RAM on HVF

Local branch `experiment/hvf-private-library-backing`, commit `2636dce`, uses a private macOS file mapping for eligible large reads from an immutable root archive. While the vCPU is stopped for the read, the tender unmaps the affected guest physical range from HVF, replaces the host backing and re-registers the range with its previous guest access flags. Unaligned edges use an ordinary copy. The guest keeps its virtual addresses and private-write behavior. Large archive members are aligned to the host’s 16 KiB pages.

The final comparison used the branch’s standard kernel and tender builds, an aligned root disk, the release with its original disk layout, and preloaded Apple Container. Each median covers 24 timings or six separate host VM-process lifetime peak footprints per workload and platform. All 180 launches passed.

| Workload and metric | Solo5 release | Private file backing | Preloaded Apple |
|---|---:|---:|---:|
| JavaScript, ms | 400.6 | 393.4 | 361.6 |
| JavaScript, MiB | 531.1 | 402.6 | 959.8 |
| Verified screenshot, ms | 400.5 | 389.8 | 354.7 |
| Verified screenshot, MiB | 624.4 | 502.4 | 990.1 |

Private backing reduced release startup times by 1.8% and 2.7% in this batch. Against preloaded Apple it took 8.8% and 9.9% longer, with 58.1% and 49.3% lower measured footprints. The footprint is for the host VM process; system-wide filesystem cache residency is outside this metric. In three diagnostics per workload the branch rebound 183.77 MiB in 231 operations for JavaScript and 210.84 MiB in 270 operations for screenshots. Across those runs, median summed host times for unmapping from HVF, replacing the host mapping, and registering it with HVF were 0.37 / 0.78 / 0.30 ms and 0.44 / 0.87 / 0.35 ms. Subsequent page access costs fall outside those intervals.

Earlier aligned-archive comparisons measured a more consistent memory benefit than speed benefit. Across two batches, general private backing used 396.5–399.5 MiB for JavaScript and 489.1–499.3 MiB for screenshots. Relative to the aligned guest-copy control the headless medians improved by 1.9–4.2 ms; screenshot medians ranged from 6.0 ms faster to 1.5 ms slower. Limiting the change to ELF headers (`private-file`), requiring matching alignment in the guest (`congruent`), touching every host page (`prefault`) and requesting OS read-ahead (`advise`) yielded no consistent speed improvement over the general path. The CSV’s `private-all` is the general prototype; `branch-rebind` is the branch build. The 816 preliminary benchmark launches passed. [All comparison trials](hvf-private-backing.csv).

A host-only mapping replacement initially failed a full byte comparison and Chromium exited with status 132 before making a system call. Refreshing the HVF mapping fixed both failures. The [private-library probe](../scripts/test-private-library) compares all mapped libc bytes with file reads, passes bytes through a pipe, changes protection, checks parent and child private writes, and unmaps and replaces a page. The release and branch passed, including the branch’s forced block-extent fallback. An instrumented run observed 1,703,936 bytes rebound in the probe. The branch also passed all three runtime tests in each of the two block modes and all eight Linux/Solo5 display and headless compatibility cases.

### Timing Chromium with the same executable in both guests

The release and private-backing kernels each ran the same static arm64 [exec timer](exec-timer.c) as Apple Container. The timer measures Chromium from immediately before exec through process exit. The benchmark checked the DOM result of 42 and the exit status. In 24 timings per platform, the release took 399.4 ms, private backing took 395.5 ms, and preloaded Apple took 355.1 ms. Six separate peak-footprint trials per platform measured 528.7, 403.7 and 962.5 MiB respectively. The timing gap persisted when both guests used the same measurement boundaries.

Three instrumented launches per workload on the private-backing kernel measured a median 40.2 ms preserving private pages across forks during headless startup and 33.0 ms through screenshot verification. Address-space setup took 2.7 and 2.3 ms respectively. These are cumulative guest times inside the named routines. They do not measure how long Linux spends doing equivalent work.

Two alternatives compared contiguous runs of file-origin pages at fork before reusing immutable archive backing. Checking runs in the guest took 381.8 ms headless and 376.8 ms for screenshots, versus 379.0 and 373.5 ms with the existing private-backing kernel. Sending the larger checks to the host took 404.3 and 439.7 ms. Each median covers 24 timings. The guest comparisons preserved full-page byte equality checks.

Another prototype saved contiguous runs of modified fork pages in a child-owned frame. Its two implementations used a guest memory copy or a macOS virtual-memory copy. The second variant refreshed both HVF mappings after the host copy. All four kernels tested with a two-generation private-write probe preserved each process’s expected bytes and the original file contents. The traced host-copy variants each copied 1,703,936 bytes during that probe.

| Fork implementation | Headless time (ms) | Headless peak (MiB) | Screenshot time (ms) | Screenshot peak (MiB) |
|---|---:|---:|---:|---:|
| Current private-backing branch | 388.0 | 402.0 | 384.4 | 482.7 |
| Grouped guest copies | 378.1 | 403.1 | 387.7 | 485.4 |
| Grouped host copies | 390.7 | 352.2 | 548.2 | 452.0 |
| Preloaded Apple | 354.3 | 960.0 | 357.8 | 990.3 |

Capturing runs before checking for reusable archive pages increased successful host-copy calls from 64 to 615 on headless launches and from 48 to 461 on screenshot launches. This version took 418.9 and 412.2 ms with the host copy, versus 396.2 and 381.5 ms on the current private-backing branch in the same batch. Neither snapshot variant consistently reduced both time and memory across workloads. The release and private-backing branch retain their existing fork implementations. The CSV records 882 successful launches across the common-timer control, page comparisons, timing-only pilot and two grouped-copy comparisons. [Private-fork comparison trials](private-fork-comparison.csv).

### Duplicate archive comparisons during fork

A fork can compare consecutive identity-mapped pages to the immutable archive and share the matching prefix. When the first unequal page needs a private snapshot, the ordinary page handler looks up its origin and compares the same bytes again. Three instrumented launches per workload counted a median 27,059 redundant comparisons before DOM output and 18,092 before the verified screenshot on the private-backing guest. A separate attempt to reuse previous snapshots by source address found only 279 full-page matches in 67,085 lookups before DOM output and 63 in 54,246 before the screenshot (medians).

The prototype passes a mismatch to the private snapshot code only within the current synchronous fork call. It retains the full comparison when metadata or permissions stopped the scan. On the private-backing branch, the first prototype saved 5.1 and 6.2 ms headless in two batches of 24 timings per case. The screenshot result changed direction, from 36.5 ms faster to 26.8 ms slower. A second implementation processes the unequal page immediately after borrowing the matching prefix. The table compares this implementation on the standard release with the original release and preloaded Apple Container.

| Workload | Initial release / candidate / Apple (ms) | Repeat release / candidate / Apple (ms) | Repeat release / candidate / Apple peak (MiB) |
|---|---:|---:|---:|
| Headless DOM | 399.05 / 394.95 / 362.85 | 383.55 / 388.50 / 346.65 | 530.55 / 530.85 / 960.50 |
| Verified screenshot | 403.40 / 394.30 / 353.65 | 389.40 / 398.80 / 342.70 | 625.60 / 624.10 / 989.65 |

The initial comparison used 20 timing rounds and five separate footprint rounds. The repeat used 24 and six and ran the screenshot first. The release and private-backing variants of the candidate passed the runtime, fixed and PIE exec probes in both archive modes, both private-library probes, a two-generation private-write check in both modes, and all eight Linux/Solo5 browser compatibility cases. Re-verifying and extracting the Soma sources produced a byte-identical standard candidate kernel. Startup gains did not repeat on the standard release. The candidate is available locally at `154054d` on `experiment/fork-archive-mismatch`.

### Indexing shared libraries in the guest image

The original guest archive omits `/etc/ld.so.cache`. Debian arm64 `ldconfig` indexed the libraries extracted from each aligned guest archive with symlink changes disabled. Appending the index preserved existing file offsets. The headless index listed 87 libraries and the display index listed 97. In a `chrome --version` loader trace, both images tried the same 79 library paths. Without the index the loader searched its default directories and found each library in the first directory. With the index the loader resolved those paths directly.

Over 24 timings and six separate peak measurements per case, indexed versus original private-backing startup was 396.65 versus 393.35 ms headless, and 388.10 versus 416.15 ms for screenshots. Preloaded Apple took 362.20 and 358.05 ms. The index alone did not improve both workloads. Across 18 further `--version` launches (six each for indexed, original and Apple), glibc reported 1,115,486 relative relocations in each run. The five uninstrumented comparison batches in this section contain 1,030 successful launches. [Fork and library-index trials](fork-and-loader.csv).

### Timing the dynamic loader and the rest of headless startup

A static arm64 wrapper recorded the monotonic time immediately before exec. A shared-library constructor loaded with `LD_PRELOAD` reported its PID and monotonic time, and the wrapper timed process exit. The primary marker matches the PID the wrapper launched. The median times below are from 12 launches per platform running the offline DOM fixture. Every launch returned 42 and exited successfully. Instrumentation writes and the small startup library are included. The third column includes Chromium initialization, child processes, scheduling, JavaScript and shutdown.

| Platform | Exec to primary constructor (ms) | Primary constructor to exit (ms) | Exec to exit (ms) |
|---|---:|---:|---:|
| Standard Solo5 release | 25.89 | 375.72 | 402.34 |
| Solo5 private backing | 18.99 | 378.56 | 397.68 |
| Preloaded Apple | 10.64 | 337.55 | 349.17 |

Each DOM launch reported six distinct constructor timestamps. From the final observed constructor to browser exit, median elapsed time was 275.23 ms on the release, 276.53 ms with private backing and 196.92 ms on preloaded Apple. The marker records a loaded process reaching the constructor. Child processes can overlap and reach that point in different orders. These intervals do not identify an individual process or function as the cause of the delay.

With `--version`, exec to the primary constructor took 24.11, 18.86 and 9.70 ms, respectively. A separate control launched Chromium through its normal ELF interpreter with `LD_TRACE_LOADED_OBJECTS=1`. It wrote dependency listings to a guest file and checked the output for a resolved library and missing dependencies after stopping the timer. Listing took 18.25, 9.65 and 1.60 ms. Ordinary version startup with the same output handling took 27.50, 20.20 and 11.75 ms. This puts about 8 ms of extra time on the private-backing guest in the path that loads and lists dependencies. The controls do not directly time relocations.

The raw data also includes a preliminary control invoking the loader executable directly with console output (`ldstage`), which changes the executable-mapping and output paths. Use `loadtrace` for the normal exec comparison. All 216 diagnostic launches passed. [Loader and constructor trials](loader-stages.csv).

### Headless navigation, DOM output and exit

This initial diagnostic inherited the Xvfb harness’s display environment. The launcher-matched repeat appears above. The calculator fixture recorded the navigation time origin and the page clock immediately after computing 42. The primary browser wrote its DOM to a pipe. A static arm64 wrapper in each guest recorded when it observed the result element and when `waitpid` returned successfully. It ran the same executable and arguments on all platforms. Each platform had 24 launches in balanced, randomized order. All 72 returned the expected DOM and exited successfully.

| Median interval (ms) | Solo5 release | Solo5 private backing | Preloaded Apple |
|---|---:|---:|---:|
| Exec to navigation time origin | 326.85 | 327.60 | 286.74 |
| Navigation origin to calculator result | 12.60 | 12.35 | 9.00 |
| Calculator result to observed DOM output | 30.66 | 30.48 | 14.79 |
| Observed output to browser exit | 17.68 | 17.62 | 38.84 |
| Exec through successful exit | 389.00 | 389.15 | 349.43 |

The release reached navigation 40.11 ms later, then spent another 15.87 ms longer between the computed result and its observation at the pipe. After that observation Solo5 reached exit 21.16 ms sooner. The output interval includes Chromium's DOM dump and scheduling the pipe reader. Exec-to-origin uses the guest real-time clock alongside the web timestamp. The wrapper checked real-time against monotonic elapsed time in every trial, with less than 1 ms difference throughout. Phase medians are calculated independently. [Per-launch timestamps and intervals](dom-startup-phases.csv).

In a separate 12-launch-per-platform series, a preload constructor recorded its timestamp before inspecting its own executable name and Chromium process-type argument. All 36 DOM launches reported a primary browser, two Crashpad handlers, two zygotes and one utility exec. Fork-only children do not run the loader constructor. Times are medians from the primary exec.

| Milestone (ms) | Release | Private backing | Preloaded Apple |
|---|---:|---:|---:|
| Primary browser constructor | 25.71 | 18.48 | 10.05 |
| First zygote constructor | 63.51 | 58.09 | 34.81 |
| Second zygote constructor | 84.24 | 75.09 | 36.73 |
| Utility constructor | 126.27 | 119.50 | 157.58 |
| Navigation time origin | 336.66 | 326.88 | 291.19 |

Private backing reached the utility constructor 38.08 ms earlier than Apple, yet reached navigation 35.69 ms later. That leaves a longer interval between these observed events on Solo5. The trace does not establish that the browser waits on the utility for that entire interval. [Process start observations](dom-process-starts.csv).

### File-backed read size and the font cache

The private-backing guest normally routes archive reads of at least 128 KiB through the host. A four-way test changed only the guest threshold. The host applied the same alignment, boundary and permission checks throughout. Each platform contributed 12 timing runs and four separate memory runs per workload.

| Minimum read | Headless time / peak (ms / MiB) | Screenshot time / peak (ms / MiB) |
|---|---:|---:|
| 64 KiB | 389.45 / 394.50 | 424.15 / 481.15 |
| 128 KiB | 390.10 / 396.40 | 377.90 / 485.60 |
| 512 KiB | 389.05 / 431.80 | 384.15 / 514.35 |
| Preloaded Apple | 359.45 / 960.35 | 348.95 / 989.05 |

A separate Fontconfig diagnostic found that all three font directories in the root archive received new modification times when Kykeon booted. Fontconfig therefore rescanned the directories even with the previous boot’s indexes present. The Soma archive-loader change restores the modification time from each directory header. On a subsequent boot, Fontconfig checked each directory's timestamp, accepted all three indexes and issued zero cache writes. Apple Container also accepted all three indexes generated from its own font tree. Both checks required the DOM result of 42.

A four-way comparison ran the timestamp fix on the private-backing guest throughout. The cached Solo5 disk appended the three indexes without moving existing file data. Preloaded Apple copied its three indexes into the system font cache before the timer started. All guests used the same font and a fresh browser profile. Each row shows medians over 24 timings and six separate peak measurements per workload.

| Font cache | Headless time / peak (ms / MiB) | Screenshot time / peak (ms / MiB) |
|---|---:|---:|
| Solo5, generated on launch | 385.75 / 399.90 | 403.80 / 499.05 |
| Solo5, staged | 383.65 / 397.65 | 427.20 / 502.85 |
| Preloaded Apple, generated on launch | 358.20 / 960.35 | 350.20 / 990.00 |
| Preloaded Apple, staged | 271.60 / 960.90 | 266.55 / 990.65 |

An additional 48-run Apple control mounted the same source directory and copied the same three files before timing in both cases. Copying them to a directory Fontconfig never searches took 265.60 ms headless and 269.55 ms on screenshots, versus 270.10 and 266.75 ms with valid indexes. The earlier four-way batch’s Apple speedup therefore cannot be attributed to the indexes. All eight standard browser compatibility checks passed with the archived font metadata and staged indexes. Kykeon commit `bc4552c` implements the timestamp correction in Soma. Staging the indexes did not consistently reduce Solo5 startup. The private-backing threshold remains 128 KiB. All 368 launches across the threshold and cache comparisons passed. [Timing and footprint trials](font-cache-and-remap.csv).

## Nonblocking epoll on the Soma guest

At `15ce0ab`, a zero-timeout epoll wait removes closed watches and collects readiness immediately. Previously it also built a list of watched objects and consulted their timer deadlines even though the call would return immediately. Blocking waits still use the earliest timer deadline.

| Build and workload | Previous Solo5 | Updated Solo5 | Preloaded Apple Container |
|---|---:|---:|---:|
| Standard build, headless JavaScript | 381.7 ms | 374.6 ms | 334.4 ms |
| Standard build, verified Xvfb screenshot | 379.0 ms | 370.8 ms | 321.8 ms |
| Regenerated Kykeon inputs, headless JavaScript | 378.4 ms | 366.5 ms | 335.3 ms |
| Regenerated Kykeon inputs, verified Xvfb screenshot | 414.4 ms | 360.2 ms | 329.1 ms |

The standard build saved 7.1 ms on headless JavaScript and 8.2 ms on screenshots. It took 12.0% and 15.2% longer than preloaded Apple Container in this batch. Median peak host VM-process footprints were 530.7 versus 960.4 MiB for JavaScript and 630.7 versus 989.6 MiB for screenshots. The previous Solo5 image measured 529.8 and 624.9 MiB in the same batch.

Both batches used the M4 Pro, one vCPU, 4 GiB and the same guest workloads. Each repeated all six launch orders. The standard comparison used 24 timings and six separate footprint trials per case and workload. The batch with regenerated Kykeon inputs used 12 timings per case and workload. All 252 launches passed. A separate guest probe used 16 eventfds and 4,000 immediate empty polls, then checked ready, closed and timer-backed descriptors. Median time for the empty polls across four trials fell from 22.6 to 19.1 ms. Standard kernel SHA-256 was `601c15e490d64e9f0277cc73a78655cf25231a9d8ba42471c4928c5690ce0f2b`. [Browser trial data](soma-epoll-startup.csv).

## Soma rewrite measurements

On an Apple M4 Pro, the optimized Soma guest took 6.7% longer than preloaded Apple Container to complete headless JavaScript and 9.6% longer to produce verified screenshot pixels. Its median peak host VM-process footprint was 45.6% lower for JavaScript and 37.2% lower for the screenshot.

| Batch | Workload | Solo5 / Apple time (ms) | Solo5 / Apple peak footprint (MiB) |
|---|---|---:|---:|
| Initial rewrite | Headless JavaScript | 490.5 / 354.8 | 527.7 / 960.5 |
| Optimized rewrite | Headless JavaScript | 374.2 / 350.8 | 522.5 / 960.2 |
| Initial rewrite | Xvfb screenshot | 537.3 / 352.4 | 622.7 / 990.9 |
| Optimized rewrite | Xvfb screenshot | 394.5 / 360.0 | 620.9 / 988.8 |

Each row gives the median of 24 timing runs and six separate footprint runs per platform. Every launch used one vCPU, a 4 GiB limit and a fresh browser profile. Linux preloaded the files before timing. The screenshot timer covered Xvfb launch through pixel verification. The headless case used the Solo5 guest’s process completion timer and Apple guest shell timestamps around namespace setup and Chromium exit. All launches returned the expected result. VM boot is outside both timers. The memory measurement includes preload and boot.

The optimized guest used the callback-bind lowering in Soma commit `33f66dd537`, regenerated Kykeon inputs, and locally prepared syscall services. Its kernel SHA-256 was `c3bdcf5383393aa15a0962ef4b0eef64595c7fc8c93938cfac57ecff93774c23`. The two batches ran separately. [Initial rewrite trials](soma-rewrite-performance.csv) and [optimized rewrite trials](soma-startup-remeasurement.csv).

### Apple Container file-cache control

Browser commit `9151605` and Soma’s callback-bind lowering were measured with the prepared sources from Kykeon `94bfa1e`. Each fresh VM received one vCPU and 4 GiB of configured memory. All six possible platform orders ran four times per workload for timing and once for peak footprint. All 180 launches passed. The Linux arms differed only in guest file preloading before the timer. Host file caches remained available in every arm.

| Workload | Metric (median) | Kykeon/Solo5 | Fresh Apple Container | Preloaded Apple Container |
|---|---|---:|---:|---:|
| Headless JavaScript | Startup (ms) | 391.2 | 795.7 | 356.2 |
| Headless JavaScript | Peak footprint (MiB) | 530.8 | 658.1 | 960.5 |
| Verified Xvfb screenshot | Startup (ms) | 380.9 | 762.7 | 351.0 |
| Verified Xvfb screenshot | Peak footprint (MiB) | 625.8 | 685.6 | 990.2 |

Compared with fresh Linux, Solo5 saved 50.8% of elapsed time for headless JavaScript and 50.1% for screenshots. Compared with preloaded Linux, Solo5 took 9.8% and 8.5% longer, respectively. The preload increased the measured Linux VM-process lifetime peak by 302 MiB for JavaScript and 305 MiB for screenshots. The clock excludes VM boot and preload. Peak footprint includes both. Kernel SHA-256 was `683bb37e5d5ce9068ffd90be497687bfc7ee41c61d6c418d6f188ee043f7e858`. [Individual cache-control trials](soma-startup-cache-control.csv).

## Earlier measurements

With the [shared font mapping fix](#shared-font-mapping), the verified screenshot was 2.65% slower and headless JavaScript was 3.50% slower than preloaded Apple Container. Peak VM-process footprints were 37.85% lower and 44.72% lower, respectively. These figures use the same median within-batch percentage comparison as the preceding release.

Before the shared font mapping fix, across five batches Chromium on Kykeon/Solo5 was **0.10% faster** to produce a verified Xvfb screenshot and **0.93% slower** to render and exit with the expected headless JavaScript result, compared with preloaded Apple Container. Median peak VM-process footprint was 37.03% lower for the screenshot and 44.69% lower for headless JavaScript. These figures are medians of within-batch percentage differences. 3 of five batches were individually within the 1% slowdown limit on both workloads. See the [release measurements](#scheduler-release-build).

Across four comparisons of the [socket endpoint cache](#socketpair-endpoint-lookup) in revision `ee43b1c`, Kykeon took 2.02% longer for the screenshot and 0.62% less time for headless JavaScript than preloaded Apple Container. Those figures are medians of the four within-batch percentage differences. Peak VM-process footprints were 36.81% and 44.40% lower. Two batches met the 1% target on both workloads. Each platform contributed 90 timings and 13 separate footprint measurements per workload.

Across [four comparisons of the preceding fork optimization](#rebuilt-fork-optimization), the median within-batch difference from preloaded Apple Container was 4.81% slower for the verified screenshot and 1.61% slower for headless JavaScript. Peak VM-process footprint was 36.26% and 44.59% lower respectively. These comparisons used 90 timing runs and 13 separate footprint measurements per platform per workload.

The [fork range comparison](#skipping-fork-ranges-with-complete-backing-records) measured screenshot startup 0.2% and 1.9% slower than preloaded Apple Container in two independent batches. Headless JavaScript took 0.4% and 2.3% longer. Median peak VM-process footprint was 35–36% lower for the screenshot and 44% lower for headless JavaScript.

Two earlier comparisons of the [archive offset index used during fork](#remembering-archive-offsets-during-fork) put Kykeon within 0.7–1.6% of preloaded Apple Container for the verified screenshot and 0.3–4.5% for headless JavaScript. Kykeon used less peak physical memory for both workloads in both comparisons.

The [guest scheduling comparison](#guest-scheduling-and-namespace-child-startup) at `fe23be2` measured 336.7 ms to the first verified frame on Kykeon and 317.1 ms on preloaded Apple Container. Median peak VM-process footprints were 653.7 and 990.2 MiB. An independent repeat measured a 5.7% screenshot time gap.

At revision `a87c490`, a fresh Kykeon/Solo5 guest took a median 828 ms to produce a verified screenshot. Apple Container took 720 ms in a fresh Linux VM and 338 ms when the guest had preloaded browser and display files. The same host ran all three cases with one vCPU, 4 GiB of configured VM RAM, a fresh browser profile, and the same arm64 ungoogled Chromium 156.0.8078.79 binary.

| Workload | Platform and storage state | Median time | Median peak VM-process footprint | Median peak sampled VM-process RSS |
|---|---|---:|---:|---:|
| Xvfb screenshot | Kykeon / Solo5, read-only root archive | 828 ms | 677 MiB | 909 MiB |
| Xvfb screenshot | Apple Container, fresh VM | 720 ms | 685 MiB | 965 MiB |
| Xvfb screenshot | Apple Container, files preloaded | 338 ms | 989 MiB | 1,600 MiB |
| Headless DOM | Kykeon / Solo5, read-only root archive | 412 ms | 564 MiB | 783 MiB |
| Headless DOM | Apple Container, fresh VM | 833 ms | 689 MiB | 984 MiB |
| Headless DOM | Apple Container, files preloaded | 423 ms | 981 MiB | 1,586 MiB |

## Measurement

The screenshot clock starts just before the guest launches Xvfb. An Xlib client waits for the page to paint, reads the entire 800×600 X11 root window and verifies the seven segments of each digit in the JavaScript calculator result. The timer stops after that check. Both guests used `--ozone-platform=x11 --disable-gpu --in-process-gpu`. PNG encoding, host export, VM boot, and browser shutdown are outside this measurement.

The headless clock covers Chromium launch through exit. Each sample must return the serialized DOM containing `<output>42</output>` and exit successfully. This case uses the original headless fixture and Chromium flags. The two workloads have different end points.

The host rotated case order across seven screenshot trials and five headless trials per case. Every trial booted a fresh guest. The Linux image contained the payload before boot. The preloaded Linux case read Chromium and library files before the timer, plus Xvfb and keyboard data for the screenshot. Guest file cache and any host caching are reflected in the results. The fresh Linux case made no explicit preload or eviction request.

Memory came from three additional launches per case to keep the sampler out of the timing trials. The host polled macOS `proc_pid_rusage` for the Solo5 HVT process or the new Virtualization.framework VM process. Footprint is the largest observed lifetime peak reported by macOS. RSS is the highest sampled resident size. Both cover the VM process, including preparation and guest startup. Shared host services, auxiliary launcher processes and independently charged filesystem cache are outside the accounting. These figures measure the short fixture workload. Long-running browsing and multiple tabs may have different peaks.

## Configured VM memory

The screenshot passed at **3,296 MiB** on Solo5 and **288 MiB** on Apple Container with no preload. Both passed on three launches at their respective settings and failed three launches one 32 MiB step lower. A separate instrumented run at those passing limits took 939 ms on Solo5 and 1,414 ms on Apple Container. Solo5 reported an out-of-memory exception at 3,264 MiB. The 256 MiB Linux runs failed to produce the required pixels, and logged V8 out-of-memory errors.

The headless DOM workload passed at 3,232 MiB on Solo5 and 288 MiB on Apple Container, each on three launches. The next lower settings were 3,200 MiB on Solo5, which failed, and 256 MiB on Linux, which timed out on all three launches.

Kykeon's current guest manifest reserves almost 3 GiB of address space below the kernel, whose text begins at `0xc0000000`. This layout helps explain why Solo5 requires a large configured VM even though the host charges a much smaller physical footprint. Capacity figures are the smallest verified settings at 32 MiB resolution for this build and workload.

The [individual trials](display-memory.csv) include plain timings, instrumented runs, and capacity checks.

## Smaller Solo5 layout

The optional compact build moves kernel text from 3 GiB to 2 GiB and reduces the low guest memory grant by the same 1 GiB. At **2,816 MiB** of configured VM memory, the screenshot passed three times with a median host footprint of **678 MiB**. At **2,272 MiB**, it also passed three times, but the median host footprint rose to **1,007 MiB**. A 2,240 MiB run failed. The 2,816 MiB configuration also passed the runtime suite and headless JavaScript fixture. These checks cover the offline fixtures, not a multi-tab session.

The HVT tender can map the 548 MiB screenshot archive directly when it fits above the kernel with room for the guest heap. At 2,272 MiB that mapping cannot fit. The fallback uses block reads, and the measured host footprint is higher. Lowering kernel text to 1,536 MiB in another trial left only 1,150 MiB in the low Linux allocator after the private frame reservation. The dynamic loader failed to map a shared library in the zygote process.

To build the compact image and run the offline headless fixture on Apple Silicon from the repository root:

```sh
scripts/build-kernel --compact
SOLO5_HVT_BLOCK_EXTENTS=1 SOLO5_HVT_READONLY_BLOCK=rootfs opam exec --switch=kykeon -- \
  solo5-vmnet --mode=host --isolate -- _build/solo5-hvt \
  --mem=2816 --block:rootfs=_build/rootfs.tar --block-sector-size:rootfs=4096 \
  -- _build/browser-compact.hvt --ipv4-only=true --cwd=/home/browser \
  --env=HOME=/home/browser --env=LANG=C --stdin-null --console=raw --timeout=60 \
  '--cmd=/opt/chromium/chrome\ --headless\ --user-data-dir=/tmp/browser-profile\ --dump-dom\ file:///fixtures/calc.html'
```

## On-demand archive pages in the compact guest

At 2,272 MiB of configured RAM, the compact browser saved **236.5 MiB (23.4%)** of peak host footprint and took **99.5 ms (9.3%)** longer to produce the verified screenshot. The same M4 Pro ran both builds with the same 548 MiB archive and the same guest memory limit. The comparison rotated build order across three fresh launches per build for memory, then five separate launches per build for time.

| Compact browser at 2,272 MiB | Median peak VM-process footprint | Median time to verified pixels |
|---|---:|---:|
| Prior block-read fallback (browser `ddcc45b`, Solo5 `807d879`) | 1,011.2 MiB | 1,073.7 ms |
| Bounded mappings (browser `003840e`, Solo5 `34c3db4`) | 774.7 MiB | 1,173.2 ms |

When the full archive cannot fit, the tender reserves 4 MiB within the VM limit and maps up to 64 immutable 64 KiB regions on demand. Forked processes can retain unchanged pages by file offset. The guest streams other root filesystem reads through a separate 64 KiB buffer. The measurements include all three changes together.

At **2,256 MiB**, the new build passed six of six launches, while the prior build passed one of three. At **2,240 MiB**, the new build passed one of four, and at **2,224 MiB** it failed all three. At **2,816 MiB**, the whole archive fit and the updated build passed three of three with a median host footprint of **679.6 MiB**. The larger VM setting remains the more memory-efficient choice on this host for this fixture.

The browser launcher enables this fallback automatically. To exercise it with the small runtime test archives on Apple Silicon, run `SOLO5_HVT_BLOCK_EXTENTS=force scripts/test-runtime` after building the kernel and tender. Set the variable to `0` to disable bounded mappings.

## Nonblocking X11 writes

At browser revision `70c8f25`, the same Xvfb screenshot took **450 ms** on Kykeon. The launch used **638 MiB** of peak host footprint. Against a fresh Apple Container, both the screenshot and the headless DOM used less time and host memory. Against preloaded Linux, the screenshot still took **37.7% longer**. The headless DOM finished faster in both comparisons.

| Workload | Kykeon time / peak footprint | Fresh Linux time / peak footprint | Preloaded Linux time / peak footprint |
|---|---:|---:|---:|
| Xvfb screenshot | 449.6 ms / 637.6 MiB | 708.8 ms / 687.0 MiB | 326.6 ms / 989.5 MiB |
| Headless DOM | 386.2 ms / 557.9 MiB | 811.0 ms / 686.1 MiB | 420.3 ms / 979.0 MiB |

All cases used one vCPU, a 4 GiB VM limit, and the fixtures and measurement boundaries described above. Timing medians cover seven screenshot launches and five headless launches per platform. Memory medians cover three additional launches per workload and platform. See the individual trials in [display-memory.csv](display-memory.csv).

Xvfb sends framebuffer data over a nonblocking Unix socket. Kykeon used to gather every byte described by a `writev` call before testing how much space the socket had. When the buffer filled, Xvfb retried the remaining bytes, which Kykeon copied again. The browser now gathers only the prefix that fits and also avoids allocating intermediate strings when reading guest memory. In a separate rotating comparison at 4 GiB, the two changes together reduced the median screenshot time from **773.3 to 445.7 ms** and peak footprint from **678.3 to 641.4 MiB**. The runtime suite checks partial writes across vector boundaries, a full socket returning `EAGAIN`, and byte-for-byte delivery after a retry.

The compact build passed three of three screenshot trials at 2,224 MiB. At 2,208 MiB one of three passed. The other two produced the right pixels and then ran out of memory before clean exit.

Two follow-up changes were tested and discarded. Moving bulk file copies to the tender gave median screenshot times of 453.6 ms versus 453.0 ms for the release and raised peak footprint to 798 MiB. Lowering the threshold for file-backed ELF segments to 256 KiB gave 457.9 ms versus 452.3 ms. Disabling X11 MIT-SHM in a separate preloaded Linux control gave 258.3 ms versus 261.0 ms with it enabled across seven runs each.

Five diagnostic launches timestamped the first white or background-colored probe pixel and the final verified readback. These landmarks occurred at 222 and 433 ms on Kykeon, and 136 and 241 ms on preloaded Linux. A white probe pixel can appear before the calculator paints. A separate three-run guest profile measured a median 24 ms in the private-page snapshot routine across all forks before verification.

## Pathname lookup during browser launch

Revision `3453c20` checks for a socket while opening the resolved filesystem node. Previously, creating the X11 socket triggered an extra pathname lookup for subsequent opens. In 15 alternating screenshot trials per build, the previous median was 491.4 ms and the new median was 472.2 ms (3.9% faster). Three additional instrumented runs per build gave 639.8 and 640.6 MiB respectively. The runtime suite also checks the errors returned when opening a socket through a symlink, with exclusive creation, or as a directory.

| Workload | Kykeon time / peak host footprint | Fresh Linux time / peak host footprint | Preloaded Linux time / peak host footprint |
|---|---:|---:|---:|
| Xvfb screenshot | 472.9 ms / 638.9 MiB | 714.5 ms / 685.7 MiB | 349.0 ms / 990.6 MiB |
| Headless DOM | 380.2 ms / 563.6 MiB | 823.5 ms / 685.8 MiB | 426.0 ms / 981.9 MiB |

All 54 launches passed at one vCPU and 4 GiB per guest. The screenshot on Kykeon took 35.5% longer than on preloaded Linux. A second control ran the same static reader on both guests before starting the timer. Each read the same 408 files in the same order (573,242,567 bytes) and launched a fresh browser. Across seven trials per platform the screenshot took 427.9 ms on Kykeon and 334.0 ms on Linux, a 28.1% gap. Preloading reduced the gap but left most of it unexplained.

A diagnostic probe waited for the calculator's background color before copying the full frame. Across five launches, that color first appeared around 409 ms on Kykeon and 243 ms on preloaded Linux. The final read took about 6 ms and 1 ms respectively. Varying the guest scheduler quantum across four settings gave the lowest median at the existing default. The remaining gap is primarily before the calculator becomes visible.

Five further diagnostic runs per guest timestamped the start of navigation (`performance.timeOrigin`) and the end of the calculator's canvas drawing commands (`performance.now()`). On Kykeon the median time from launching Xvfb to navigation was 212.5 ms, followed by 165.2 ms from navigation to issuing the draw commands and 78.7 ms from there to verified pixels. On preloaded Linux the corresponding medians were 130.2, 80.9 and 53.4 ms. These are independent phase medians. The middle phase includes renderer startup, scheduling and document loading. The measurements do not isolate JavaScript execution time. An eight-run comparison with Chromium's top-chrome WebUI preload disabled gave 480.6 ms versus 466.8 ms on Kykeon and 272.3 ms versus 271.9 ms on preloaded Linux. Both release configurations retain the default browser behavior.

## CPU, memory and process startup controls

A native glibc probe saw one available CPU in each 4 GiB VM. Kykeon's base `sysinfo` reported 3 GiB, while Linux reported 3.86 GiB. Inside sandboxed Chromium, five page loads per platform instead returned `[2, 32]` for `[navigator.hardwareConcurrency, navigator.deviceMemory]` on Kykeon and `[1, 4]` on Linux. The web API values describe what the renderer exposed to the page. Peak host footprint was measured independently.

In a diagnostic build, answering the renderer namespace's current-thread affinity and memory queries changed the web API readings. Across eleven alternating screenshot launches per configuration, the release took 482.5 ms, the CPU-only change took 477.5 ms, and reporting one CPU and 4 GiB took 476.2 ms. The latter two changes used diagnostic kernels. Supplying a one-CPU topology under `/sys` in the guest archive also failed to improve screenshot latency.

The same [arm64 Linux probe](startup-costs.c) ran in six fresh guests per platform at one vCPU and 4 GiB. Build with `zig cc -target aarch64-linux-gnu.2.28 -O2 -pthread benchmarks/startup-costs.c -o startup-costs` and launch the binary inside each guest with glibc. Each measurement below is the median total for the indicated operation count. Both executables returned the same arithmetic checksum and exited cleanly.

| Operation | Kykeon | Apple Container |
|---|---:|---:|
| 8 million dependent integer updates at process start | 14.86 ms | 10.73 ms |
| 20,000 raw `getpid` system calls | 10.31 ms | 2.26 ms |
| First write to each of 8,192 anonymous pages | 2.61 ms | 5.23 ms |
| 8 sequential forks and waits with 32 MiB touched in the parent | 11.32 ms | 1.97 ms |
| 64 sequential pthread creations and joins | 0.51 ms | 0.23 ms |

A separate control repeated the arithmetic loop 40 times in each guest. By the eleventh loop the medians over four launches were 10.70 ms on Kykeon and 10.66 ms on Linux. Warming each guest with 24 loops before launching the browser still gave screenshot medians of 435.7 ms on Kykeon and 335.9 ms on preloaded Linux. The warm-up itself cost another 267 and 256 ms respectively. These controls distinguish transient CPU speed from process and syscall overhead. The microbenchmark timings cannot be added together to predict browser startup.

## Socket dispatch during startup

Revision `d26dbbe` checks a descriptor's type before searching the packet endpoint table. Ordinary file reads and writes can skip that search. The runtime and packet regression tests passed with both default archive mapping and forced block extents. In eleven interleaved timing trials per build, the verified Xvfb screenshot took 436.7 ms against 444.7 ms on the preceding runtime (`3453c20`), a 1.8% improvement. The medians of three separate peak host footprint measurements were 639.6 and 641.4 MiB respectively.

| Workload | Kykeon time / peak host footprint | Fresh Apple Container | Preloaded Apple Container |
|---|---:|---:|---:|
| Xvfb screenshot | 436.7 ms / 639.6 MiB | 695.8 ms / 688.1 MiB | 324.6 ms / 990.9 MiB |
| Headless DOM | 376.9 ms / 563.5 MiB | 794.7 ms / 688.1 MiB | 406.5 ms / 979.8 MiB |

The screenshot remained 34.5% slower than preloaded Linux. At that reference time, the 8% goal requires 350.6 ms or less. The headless DOM and both peak footprint measurements met their respective targets. Timing medians use eleven launches per screenshot case and five launches per DOM case. Each memory median uses three additional launches. All cases used one vCPU and 4 GiB per guest. [Individual trials](display-memory.csv)

## Repeated page visits during fork

Five instrumented Xvfb launches at `d26dbbe` measured a median 24.1 ms in the private-page snapshot routine before the first verified frame. Of 984,257 calls to its per-page handler, 842,682 found that the child already held a snapshot for that address. Revision `3b1442b` checks consecutive populated records together within each page-table and snapshot-index band. Five instrumented runs of the change gave 141,649 per-page calls and 21.9 ms in the snapshot routine. The runtime, static and PIE exec tests passed with the default and bounded archive mappings.

| Workload | Kykeon time / peak host footprint | Fresh Apple Container | Preloaded Apple Container |
|---|---:|---:|---:|
| Xvfb screenshot | 446.0 ms / 637.3 MiB | 709.1 ms / 682.8 MiB | 335.4 ms / 990.0 MiB |
| Headless DOM | 399.0 ms / 557.8 MiB | 829.0 ms / 684.7 MiB | 423.5 ms / 981.0 MiB |

The preceding Kykeon runtime took 451.4 ms and 638.2 MiB under the same test sequence. Screenshot timing uses eleven interleaved launches per configuration and DOM timing uses five. Peak footprint uses three additional launches per case. The screenshot remains 33.0% slower than preloaded Linux. [Individual trials](display-memory.csv)

In eight separate diagnostic runs, markers immediately before display launch and after pixel verification bounded 449.7 ms on Kykeon. A counter around the assembly guest-entry call attributed 196.4 ms to guest execution and exception entry/return. The remaining 253.3 ms includes runtime work and any time waiting or descheduled. A Linux control sampled VM-wide CPU accounting over the same landmarks. Its median samples gave 170 ms of user time, 85 ms of system plus interrupt time, and 10 ms idle or waiting, at 10 ms resolution. The counters have different accounting boundaries. In twelve sampled Kykeon launches, 544 of 4,923 program-counter samples landed in `memcpy`, including 350 called by the block-buffer-to-guest copy routine and 102 by snapshot interning.

Three launches instrumenting copies from file buffers into guest memory attributed a median **262.5 MiB and 32.1 ms** to files with more than 10 µs of cumulative copy time. Chromium's executable accounted for 48.2 MiB, its resource pack 20.1 MiB, libc 19.9 MiB, and ICU data 10.3 MiB. Chromium requested mappings with `PROT_READ` protection and the `MAP_SHARED` flag for the pack and ICU. Kykeon copied each of those assets once during launch.

In six fresh runs of a separate file-mapping probe, establishing the first shared read-only mapping of the 20.1 MiB pack took 4.05 ms on Kykeon and 0.0008 ms on preloaded Linux. Reading one byte per 4 KiB page afterward took 0.026 ms and 0.344 ms respectively, with identical checksums. On Linux, sampling `/proc/*/smaps` immediately after verifying the screenshot showed nine resource-pack mappings and a sum of 1,472 KiB resident across them, including possible double-counting of shared pages. The largest single mapping had 832 KiB resident. All four launches gave the same counts. Deferring read-only archive data until accessed could reduce first-paint work. Shared mappings must continue to observe file updates.

## Archive layout and speculative startup work

At `3b1442b`, aligning only `resources.pak` and `icudtl.dat` to 4 KiB in the root archive gave median screenshot times of 440.0 ms versus 439.8 ms with the original layout. The other archive entries retained their offsets modulo 4 KiB. Twelve alternating timing launches per archive and three separate footprint launches per archive gave peak footprint medians of 644.9 and 638.7 MiB respectively. The shared mapping still reads the file into guest RAM on first use.

A second probe counted 1,648 shared-page installation requests in a screenshot launch. None found the requested page already installed with identical permissions. Trying the existing anonymous-page optimization for installing a previously empty leaf gave 446.7 ms against 440.9 ms for the release over fifteen alternating launches per build.

Two startup controls used the same Chromium settings and Xvfb configuration on each platform. Each comparison used nine interleaved timing launches and three separate peak footprint runs per configuration and platform. The Linux harness performed the same launcher-file preparation in both arms of each control. These controls have their own baselines.

| Control | Kykeon baseline → experiment | Preloaded Linux baseline → experiment |
|---|---:|---:|
| Disable Chromium's spare renderer (`--disable-features=SpareRendererForSitePerProcess`) | 443.7 → 422.7 ms, 638.1 → 624.3 MiB | 263.8 → 249.9 ms, 991.2 → 981.8 MiB |
| Supply the compiled default XKB keymap | 447.5 → 444.4 ms, 640.6 → 642.4 MiB | 254.6 → 248.9 ms, 991.2 → 989.0 MiB |

The spare-renderer setting saved 21 ms on Kykeon, but preloaded Linux also benefited and the relative gap persisted. Subsequent navigations were outside this test. For the keyboard control, both X servers requested the same 314-byte source. The captured Linux and Kykeon binaries differed in some bytes but decoded to identical XKB definitions. A verification run on each platform checked the compiled map against its cached counterpart before measuring the cached case. Both controls retained full-frame pixel verification.

## Compiler and allocator controls

An isolated build of the Solo5 cross-compiler used OCaml 5.5.2 and the same Kykeon source and Solo5 toolchain packages as the release, with `--enable-flambda` added to the compiler configuration. The guest retained the release's `-inline 9` setting. Both the classic and Flambda guests verified the same screenshot. The Flambda build also passed the syscall, static exec and PIE exec tests with bounded archive mappings.

| Guest compiler | Median screenshot time | Median peak host footprint | Linked guest image |
|---|---:|---:|---:|
| Classic release | 461.4 ms | 643.1 MiB | 52,910,864 bytes |
| Flambda | 464.9 ms | 628.5 MiB | 49,161,472 bytes |

The table uses eleven interleaved launches per compiler and three separate footprint launches. The contemporaneous Apple Container medians were 332.5 ms / 992.0 MiB with preloaded files and 701.9 ms / 684.7 MiB in fresh VMs. Flambda reduced footprint by 14.6 MiB without improving screenshot time. Compiling Kykeon's `lx` library with Flambda `-O3` in a separate fifteen-launch comparison took 488.6 ms against 478.6 ms for classic, with peak footprints of 648.3 and 639.8 MiB. These measurements retain the classic release compiler.

An allocator variant that reused unchanged free-list tails during coalescing gave 449.2 ms versus 451.3 ms for the release, with peak footprints of 644.1 and 637.8 MiB. This tradeoff did not justify changing the release allocator.

## Host copy-on-write for shared archive mappings

The experimental branch `experiment/hvf-shared-file-copy` at `09f1684` uses macOS copy-on-write for eligible large, read-only shared file mappings. Aligning archive entries to the host's 16 KiB page size lets the tender copy full pages this way. The guest still owns the destination mapping. Runtime tests checked reads, writes through a file descriptor, shared aliases, visibility across fork, and alias lifetime after unmapping.

| Platform and archive | Screenshot | Peak footprint | Headless DOM | Peak footprint |
|---|---:|---:|---:|---:|
| Kykeon release, original archive | 474.7 ms | 638.0 MiB | 420.3 ms | 557.9 MiB |
| Kykeon release, aligned archive | 472.1 ms | 640.4 MiB | 422.7 ms | 557.5 MiB |
| Kykeon experiment, aligned archive | 468.7 ms | 613.6 MiB | 415.5 ms | 534.2 MiB |
| Apple Container, preloaded files | 350.9 ms | 991.7 MiB | 447.2 ms | 981.4 MiB |
| Apple Container, fresh VM | 725.6 ms | 686.0 MiB | 839.7 ms | 685.1 MiB |

Each launch used one vCPU and 4 GiB. The table gives median times across ten screenshot or seven headless timing trials per configuration. Peak host physical footprint uses three separate launches per workload and configuration. All 115 launches passed. Rows prefixed with `sharedbranch-` in the CSV identify these trials.

Against the release with the same aligned archive, copy-on-write saved 26.8 MiB for screenshots and 23.3 MiB for headless DOM. Screenshot time improved by 3.4 ms in this batch. The timing difference varied across experiments. In an eight-trial probe of Chromium's 20.1 MiB resource pack, the median first mapping fell from 4.27 to 2.29 ms, while subsequently touching every page rose from 0.03 to 1.52 ms. This moves some work to first access. The experiment remains off the release branch.

The experimental screenshot still took 33.6% longer than preloaded Apple Container. Reaching the 8% time target in this comparison requires 379.0 ms or less, a further 89.7 ms reduction. Headless time and both footprint measurements already meet the target.

### Where the remaining screenshot time goes

Eight additional screenshot launches instrumented the release guest and host runner. From the guest's startup marker to its first verified frame, the median interval was 474.7 ms. The runner spent 471.0 ms inside Apple's `hv_vcpu_run` and 3.8 ms outside it, across a median 4,035 returns. The guest independently recorded 208.8 ms in user mode. The median per-run difference between time inside the hypervisor call and guest user-mode time was 261.8 ms. That interval includes guest kernel execution, hypervisor work and any descheduling while inside the call. The measurement bounds the potential savings from optimizing the host runner's outer loop. A breakdown of guest kernel execution during startup would narrow the remaining search.

Eight further first-frame runs compared host wall time, host runner thread CPU time, and Hypervisor.framework's vCPU execution counter between the same two markers. The ARM counter returns Mach absolute-time units. On this M4 Pro the conversion was 125/3 ns per tick.

| Median per-run measurement | Time |
|---|---:|
| Wall time | 459.8 ms |
| Host runner thread CPU time | 459.6 ms |
| Framework-reported vCPU execution | 403.7 ms |
| Time inside the run call beyond reported vCPU execution | 52.6 ms |
| Wall time beyond runner thread CPU time | 0.24 ms |

Host scheduling delays were small in this series. The 52.6 ms residual cannot be attributed to a particular hypervisor operation using these counters alone.

### Guest allocation during first-frame startup

In eight instrumented launches the OCaml guest runtime allocated a median 129.1 million minor-heap words (about 985 MiB cumulatively), with 3,335 minor collections and nine major cycles. A separate eight-launch series timed the collector hooks and measured 9.6 ms in minor collection and 9.9 ms in major slices. The allocations are cumulative traffic across startup. Peak host footprint is measured separately.

Raising OCaml's two custom-block memory ratios to 500 gave 458.6 ms and 641.9 MiB against 454.7 ms and 647.3 MiB with the release settings. These medians use seven interleaved timing trials and three additional footprint trials per configuration. Every run verified the first frame. The release keeps its existing settings.

A synchronous allocation probe around guest syscall dispatch recorded 16.3 million words in write, 12.8 million in clone, 10.3 million in recvmsg, and 10.2 million in epoll_pwait in one representative launch. The probe counts allocation before each dispatch returns its promise. It does not include later work after a blocked syscall resumes. These observations favor tracing the sources of temporary allocations within the handlers over tuning collector thresholds.

### Terminal writes during startup

A trace of synchronous guest writes found that 42 writes to the terminal, carrying 6,606 bytes of Chromium diagnostics, allocated 14,590,572 minor-heap words and took 6.58 ms in one first-frame run. The largest individual bucket was terminal writes of 9–256 bytes. This accounts for most of the write allocation seen in the earlier trace.

Experimental commit `f19a5cb` on `experiment/terminal-ascii` renders ordinary printable ASCII directly to the terminal grid. It reuses Kykeon's byte handler for wrapping and control characters and the full writer for other parser states and input. The same 42 writes allocated 895,886 words and took 1.19 ms. The native TTY stream reference suite passed, including comparisons covering parser state, reentrant callbacks and output. A first comparison using 15 interleaved screenshot trials per build measured 432.5 ms for the prototype and 436.5 ms for the release.

| Platform | Screenshot | Peak footprint | Headless DOM | Peak footprint |
|---|---:|---:|---:|---:|
| Kykeon release | 462.3 ms | 644.7 MiB | 394.8 ms | 557.9 MiB |
| Kykeon terminal experiment | 460.1 ms | 639.0 MiB | 381.3 ms | 557.5 MiB |
| Apple Container, preloaded | 340.6 ms | 991.2 MiB | 422.9 ms | 982.6 MiB |
| Apple Container, fresh VM | 719.0 ms | 687.2 MiB | 829.6 ms | 686.9 MiB |

The four-way comparison rotated launch order and used ten screenshot and seven DOM timing trials plus three separate footprint trials per workload and platform. All 92 launches passed. The CSV trial names begin with `tty-verify-`. The prototype saved about 2.2 ms in this screenshot series. It still needs a 92.2 ms reduction to reach 108% of the preloaded Apple time (367.8 ms). The writer remains experimental given its small first-frame impact and the cost of maintaining a second implementation of printable output.

### Event scans and wakeups

Across eight verified first-frame launches, Kykeon made a median 20,732 epoll scans and visited 58,915 watched entries. A median 90.6% of scans returned no events. The scans consumed 6.84 ms in total, including their instrumentation. A separate eight-run trace counted a median 7,794 global notifications. The synchronous portion of the outermost broadcasts consumed 0.97 ms per launch. Waiters can resume later, so this latter figure excludes deferred callbacks.

A prototype ran the existing wait policy directly before binding its pending Lwt promise. Fifteen interleaved timing launches per build gave 447.4 ms for the prototype versus 444.5 ms for release. Three separate footprint trials per build gave 638.2 and 634.8 MiB respectively. All 36 launches rendered the expected frame. The native and bytecode wait tests could not build against the modified generated module because Kykeon's test projection detected a stale source map. The prototype was discarded.

A third eight-run diagnostic classified each interval from a guest user-mode trap until the next entry to user mode by its preceding trap. The largest median intervals by category were mmap (49.7 ms), clone (43.3 ms), epoll_pwait (38.2 ms), mprotect (32.7 ms), and data aborts handled outside the native file pager (29.6 ms). These intervals include scheduling and deferred work that happens before any guest thread next enters user mode. They locate where to instrument further and cannot establish that a syscall handler consumed the entire interval. The measurement ended before printing the diagnostic report.

### Mapping records during startup

Across eight instrumented screenshots, synchronous mmap handling took a median 45.5 ms and mprotect took 27.8 ms. Updating the array that records private mappings for resource limits and permissions accounted for 23.1 ms of mprotect. In a representative trace of mapping updates, 5,154 range cuts touched one existing span, with the array averaging 482 spans on those cuts. Even a single change copied the unaffected entries.

Revision `bb5043b` stores disjoint mappings in an immutable ordered tree. A range update replaces the affected entries and shares the other subtrees, including across fork snapshots. Overlapping ELF mappings retain a stable sorted representation. An instrumented tree prototype reduced median mprotect accounting time to 1.6 ms and total synchronous mprotect time to 6.2 ms. A comparison against the previous implementation matched the recorded ranges, charged bytes, point queries, and overlap queries through 100,000 randomized updates. The committed build passed the runtime and both exec tests on the normal archive and with forced block extents.

| Platform | Screenshot | Peak footprint | Headless DOM | Peak footprint |
|---|---:|---:|---:|---:|
| Kykeon, preceding release | 479.3 ms | 639.0 MiB | 416.1 ms | 564.0 MiB |
| Kykeon, ordered tree | 475.7 ms | 641.3 MiB | 427.3 ms | 553.7 MiB |
| Apple Container, preloaded | 365.1 ms | 990.1 MiB | 448.0 ms | 979.0 MiB |
| Apple Container, fresh VM | 757.6 ms | 684.5 MiB | 868.2 ms | 687.5 MiB |

The four-way comparison used ten screenshot timing runs, seven DOM timing runs, and three separate footprint runs per platform and workload. All 92 launches passed (`tree-verify-` trials in the CSV). A separate 15-trial paired screenshot comparison against a freshly rebuilt, byte-identical baseline gave 465.0 ms versus 472.9 ms. The four-way comparison shows a smaller screenshot improvement and an 11.2 ms headless slowdown. Headless time and both peak footprints still meet the 8% target. Screenshot time needs a further 81.4 ms reduction against this preloaded Apple reference.

In another eight instrumented launches on the preceding runtime, file reads inside the guest mapping operation took a median 28.5 ms before returning their promises. Instruction cache synchronization took 0.12 ms. The file-read figure includes obtaining file bytes and copying them to the requested guest addresses.

### Copying mapped archive bytes

Eight instrumented launches at the ordered-tree revision measured 744 archive reads inside the mapping handler before the first verified frame. The read-only archive view supplied 212,397,437 bytes per launch. Selecting its slices took a median 0.033 ms. Copying 211,637,717 bytes to identity-mapped guest addresses took 25.10 ms, and the one translated destination took 0.15 ms. A separate four-run comparison found just 2,847 of 51,293 full destination pages already contained the requested bytes. Comparing all pages before copying would add another read across most of the data.

Revision `0efaf95` links a 64-byte AArch64 copy loop for bulk transfers and Arm's MIT-licensed AArch64 memset from musl. Small copies and the final partial block use the guest libc. In 15 interleaved timing trials per build, widening just the archive copy loop changed screenshot time from 453.5 to 453.1 ms. Widening copies throughout the kernel gave 459.9 ms against 468.4 ms. A separate prototype with both copy and fill gave 455.5 ms against 468.5 ms. Only the full copy-and-fill implementation was retained.

| Platform | Screenshot | Peak footprint | Headless DOM | Peak footprint |
|---|---:|---:|---:|---:|
| Kykeon, previous release | 476.3 ms | 638.3 MiB | 389.4 ms | 560.3 MiB |
| Kykeon, bulk copy and fill | 471.4 ms | 641.5 MiB | 389.0 ms | 554.8 MiB |
| Apple Container, preloaded | 314.6 ms | 991.8 MiB | 456.6 ms | 980.7 MiB |
| Apple Container, fresh VM | 735.3 ms | 686.2 MiB | 859.0 ms | 688.0 MiB |

The final-build comparison rotated the four configurations and took ten screenshot and seven DOM timing samples per configuration. Peak host footprints use three separate samples per workload and configuration. All 92 launches passed and appear under `bulk-final-` in the CSV. The screenshot remains 49.8% slower than preloaded Apple Container in this batch. Its 8% threshold was 339.8 ms. A preceding comparison of the prototype measured preloaded Apple at 349.4 ms, so the percentage gap is sensitive to the reference run.

A Linux arm64 test checked 166,912 copy/fill pairs across alignments, lengths, and page boundaries, with guard pages and a read-only source. The release guest passed the runtime, static exec and PIE exec tests with both archive storage modes. Both standard and compact guests linked successfully.

### X11 socket writes during the first frame

Chromium connected to Xvfb in 27.6 ms on Kykeon and 20.4 ms in the preloaded Apple Container. Waiting for Xvfb's explicit readiness signal gave an earlier readiness timestamp on both systems, but did not improve the verified screenshot. Most of the time difference arose after Xvfb accepted connections.

In eight instrumented Kykeon launches, a median 1,062 vectored writes on Unix streams either returned a short count or made no progress. Revision `72d6f61` lets a writable pathname stream accept up to 208 KiB of queued data in one vectored write. The 64 KiB threshold still controls when a stream becomes writable again. A five-way interleaved screenshot test gave median times of 432.6, 417.6, 411.2 and 406.6 ms for the original, 208 KiB, 512 KiB and 2 MiB limits. The two larger settings both reached 648.5 MiB peak footprint, compared with 640.8 MiB at 208 KiB. The release uses 208 KiB. In a control that waited for the calculator background before requesting the full screenshot and verifying its digits, the same change reduced time from 408.8 to 401.2 ms.

| Platform | Screenshot | Peak footprint | Headless DOM | Peak footprint |
|---|---:|---:|---:|---:|
| Kykeon, previous release | 427.1 ms | 638.2 MiB | 364.5 ms | 553.3 MiB |
| Kykeon, larger socket writes | 411.7 ms | 641.4 MiB | 384.3 ms | 553.5 MiB |
| Apple Container, preloaded | 329.0 ms | 989.6 MiB | 419.0 ms | 986.0 MiB |
| Apple Container, fresh VM | 704.8 ms | 687.4 MiB | 805.7 ms | 688.3 MiB |

All 92 launches passed. The CSV records the ten screenshot and seven DOM timing runs plus three separate footprint runs per workload and configuration under `socket-window-`. The screenshot improved by 15.4 ms and headless DOM regressed by 19.8 ms in this batch. At the preloaded reference's 355.3 ms threshold, the screenshot still needs a 56.3 ms reduction. Both workloads met the peak-footprint target. The updated guest also passed runtime, static exec and PIE exec checks in both archive modes.

A separate change on local branch `experiment/socket-payloads` (`8fcec38`) cut a four-vector 64 KiB synthetic stream round trip from 87.9 to 45.1 microseconds. The full screenshot improved in one comparison and regressed in another, so this change remains experimental.

### Receiving full X11 images

With the 208 KiB write limit, eight instrumented screenshot runs recorded a median 262 pathname-stream `recvfrom` calls before frame verification. These calls consumed 24,911,468 bytes and left only 1,040 cumulative bytes queued after reads. Large image transfers usually emptied the socket. At `327c82e`, a writable stream can accept up to 2 MiB, enough for an 800×600 image at four bytes per pixel. A scalar read or receive that empties a queue containing at least 512 KiB also releases the buffer's backing allocation. The writable threshold remains 64 KiB. In eight further instrumented runs the median fell to 57 receives, with 26,827,404 bytes consumed. Vectored writes fell from 1,470 to 1,290.

Twelve alternating screenshot timings per variant and three separate footprint measurements gave 407.7 ms and 640.6 MiB for the 208 KiB limit. At 2 MiB, retaining the backing allocation gave 399.1 ms and 650.1 MiB. Releasing it after a large receive drained the queue gave 399.3 ms and 645.0 MiB.

| Platform | Screenshot | Peak footprint | Headless DOM | Peak footprint |
|---|---:|---:|---:|---:|
| Kykeon, 208 KiB limit | 409.2 ms | 641.6 MiB | 358.0 ms | 553.6 MiB |
| Kykeon, 2 MiB limit and buffer release | 404.0 ms | 643.9 MiB | 359.2 ms | 553.4 MiB |
| Apple Container, preloaded | 324.5 ms | 990.7 MiB | 411.7 ms | 981.0 MiB |
| Apple Container, fresh VM | 703.5 ms | 684.5 MiB | 811.2 ms | 688.3 MiB |

The release comparison passed all 92 launches. The CSV records ten screenshot and seven DOM timing trials plus three footprint trials per workload and configuration under `socket-drain-`. The screenshot remains 24.5% slower than preloaded Apple Container, or 53.5 ms above the 8% threshold. The guest runtime and both exec tests passed with default and forced block extents. The pathname stream test checked partial writes, backpressure, a receive of almost 2 MiB and a successful retry with byte-for-byte verification.

In a separate check, adding one-vCPU topology files to the guest archive removed one of Chromium's two CPU initialization errors. Across ten interleaved screenshot timings per archive, the median changed from 404.3 to 406.6 ms. The release keeps the existing archive.

### Renderer startup before the calculator appears

Eight launches per platform recorded the page's navigation timing, entry to its inline script, creation of its 2D canvas context, and submission of its last drawing command. The observer checked a pixel before requesting the full X11 image and verifying both digits. These diagnostic timings use a different observer from the release benchmark.

| Elapsed phase, median per launch | Kykeon | Preloaded Apple Container |
|---|---:|---:|
| Launch to navigation start | 187.2 ms | 116.9 ms |
| Navigation start to document response end | 42.6 ms | 38.1 ms |
| Response end to inline script entry | 70.3 ms | 27.6 ms |
| Script entry to canvas context ready | 0.2 ms | 0.2 ms |
| Context ready to drawing commands submitted | 21.8 ms | 6.2 ms |
| Draw submission to verified pixels | 68.2 ms | 46.9 ms |

The intervals measure elapsed time and include time other threads run. Across a separate six launches per platform and trace configuration, Chromium's navigation event identified the renderer handling the calculator URL. Its main thread spent a median 119.8 ms inside `RenderThreadImpl::Init` on Kykeon and 10.8 ms on preloaded Linux with the default trace buffer. Four additional Kykeon traces correlated the interval with the tracing service's 209,723,392-byte anonymous mapping. That one mapping consumed about 50 ms. Four runs of the ordinary screenshot workload had no corresponding mapping.

A 2 MiB recording buffer retained the startup events in all twelve traces. The tracing service's anonymous allocation shrank to 2,105,344 bytes and took less than 1 ms. Renderer initialization then measured **77.1 ms on Kykeon and 10.8 ms on preloaded Linux**. The browser's pre-main-loop startup measured 109.0 and 84.0 ms, including 35.5 and 31.0 ms creating the profile. The GPU platform initialization event measured 22.2 and 2.5 ms. These events span multiple threads and processes and can overlap. The smaller buffer still affects the workload. Release comparisons continue to use ordinary untraced launches.

Four further Kykeon launches paired the smaller trace with kernel counters in 5 ms buckets. Complete buckets inside renderer initialization covered 60–75 ms per launch. The calculator renderer's main thread spent 0.9–2.8 ms executing guest instructions in those buckets. All guest threads together spent 25.5–33.6 ms there, including 13.9–14.1 ms in the browser process. Synchronous syscall dispatch across all threads accounted for 21.7–26.6 ms. Epoll waits, socket operations and mappings each contributed. These counters do not identify when the renderer was runnable or which dependency it awaited. Kykeon's thread CPU clock currently follows the monotonic clock, so Chromium's per-thread CPU durations cannot answer that question.

Three release experiments retained the original full-frame verifier. Supplying a dynamic-linker cache built from the 97 staged libraries gave 404.5 ms versus 394.7 ms without it over ten interleaved timings per case. Direct guest string-length traversal and reusing the existing guest read path for C strings gave 397.8 and 399.6 ms versus 398.5 ms over twelve timings per case. A shorter high-page translation path gave 395.6 versus 396.4 ms. Polling devices at most once per 25 or 100 microseconds while the guest had runnable work gave 392.0 and 395.1 ms versus 392.0 ms with ordinary polling. The release keeps its existing behavior.

The [phase and Chromium event measurements](renderer-startup.csv) record each launch. For the [2 MiB trace configuration](chromium-startup-trace.json), copy the file into the guest and launch Chromium with `--trace-config-file=/path/to/chromium-startup-trace.json --trace-startup-format=json`. The trace writes to `/tmp/starttrace` after the configured second. Collect it after verifying the frame.

### Guest scheduling and namespace child startup

Four traces of the previous runtime recorded each cooperative yield made by the main thread of the renderer displaying the calculator. During its 69.0–72.2 ms initialization, the thread yielded three times and waited 63.4–66.7 ms before it could continue. That accounted for 91–92% of the interval. The runtime granted each thread up to 640 guest traps per turn. Other runnable threads could use that allowance for operations of very different cost.

At `fe23be2`, the runtime checks the elapsed time every 32 traps. Once a turn has lasted 250 microseconds, the thread yields if the scheduler has paused work ready to run. A thread still yields at the original trap-count limit. This is a cooperative scheduling budget, so an individual guest operation can take longer. In four traces of the updated runtime, cumulative renderer yield time during initialization had a median of 37.8 ms, down from 63.7 ms. One updated trace spent 240.0 ms waiting. Ordinary untraced launches determine the benchmark result.

Shorter scheduling turns initially exposed an intermittent failure before Chromium received the zygote boot message. Revision `297317b` uses the existing private-page snapshot when a new namespace child can use copy-on-write. Its regression test launches a child, changes a private mapping in the parent, wakes the child through a pipe and checks that the child reads the original value. The runtime, static exec and PIE exec tests passed with default archive mappings and forced block extents. The standard guest entry point and the compact guest configured with 2,816 MiB also produced the expected JavaScript DOM and exited successfully.

| Platform | Verified screenshot | Peak footprint | Headless DOM | Peak footprint |
|---|---:|---:|---:|---:|
| Kykeon, preceding release | 396.2 ms | 642.4 MiB | 363.3 ms | 553.7 MiB |
| Kykeon, elapsed-time scheduling | 336.7 ms | 653.7 MiB | 389.0 ms | 553.6 MiB |
| Apple Container, preloaded | 317.1 ms | 990.2 MiB | 405.0 ms | 979.5 MiB |
| Apple Container, fresh VM | 691.1 ms | 684.3 MiB | 789.9 ms | 686.1 MiB |

All 164 launches in the four-way comparison passed. Each configuration had 20 screenshot timings, 15 DOM timings, and three separate footprint measurements per workload. Versus the preceding Kykeon release, the screenshot improved by 15.0%, its peak footprint increased by 11.3 MiB, and headless DOM took 25.7 ms longer. Against preloaded Apple Container, Kykeon was 6.2% slower for screenshots and 4.0% faster for headless DOM. Its median peak footprints were 34.0% and 43.5% lower. The slowest individual Kykeon timings were 490.9 ms for a screenshot and 498.3 ms for DOM.

A second comparison alternated Kykeon and preloaded Apple Container in fresh VMs, running the DOM series first. All 80 launches passed, with 17 timing runs and three footprint runs per platform and workload.

| Workload | Kykeon | Preloaded Apple Container | Kykeon peak footprint | Apple peak footprint |
|---|---:|---:|---:|---:|
| Verified screenshot | 341.1 ms | 322.7 ms | 616.5 MiB | 989.6 MiB |
| Headless DOM | 383.7 ms | 403.8 ms | 577.8 MiB | 978.2 MiB |

Both comparisons meet the target of median elapsed time and peak footprint at most 8% above preloaded Apple Container for each workload. Both used one vCPU, 4 GiB of configured RAM and fresh browser profiles. The CSV contains all 244 measurements under `timeslice-` and `timeslice-repeat-`. Minimum bootable RAM and performance over a multi-tab session are separate measurements.

### Work before the first verified frame

In 30 instrumented launches of the released scheduler, the fastest ten screenshots had a median time of 350.6 ms and the slowest ten had a median of 504.1 ms. A Chromium child (guest PID 74) made a median of zero `gettimeofday` calls before frame verification in the faster group and 1,074.5 in the slower group. Its median futex call count rose from 16 to 813. The browser process also made more `recvmsg` calls (2,404 to 3,378.5). The guest spent only 1.3 ms longer in synchronous dispatch for the child's clock reads. These counts identify additional activity before the frame appears. They do not establish which work delayed the frame. Each timing includes the cost of instrumentation. The [per-launch measurements](screenshot-syscalls.csv) preserve the run order.

### Unix socket copies and terminal output on the elapsed-time scheduler

At `f9db913`, the browser guest gathers each outgoing Unix packet into one buffer and scatters received bytes directly from the queued payload. The runtime test covers multiple vectors, empty vectors, peeking and partial stream reads. Ordinary ASCII terminal output uses cached one-byte strings for printable cells. The original parser handles incomplete UTF-8 sequences, escape sequences and other non-ASCII input.

In a first comparison with both I/O changes, 15 verified screenshot timings per case gave 383.4 ms against 400.6 ms on the preceding release and 342.6 ms on preloaded Apple Container. A second comparison, with 16 timings and three separate footprint measurements per workload and case, gave screenshot medians of 376.3, 402.0 and 365.8 ms respectively. The prototype used the existing ASCII writer experiment. The final build also checks for a pending UTF-8 sequence before using the ASCII path.

| Platform | Verified screenshot | Peak footprint | Headless DOM | Peak footprint |
|---|---:|---:|---:|---:|
| Kykeon, preceding release | 364.6 ms | 627.3 MiB | 472.6 ms | 575.4 MiB |
| Kykeon, updated I/O | 366.5 ms | 609.0 MiB | 414.3 ms | 555.3 MiB |
| Apple Container, preloaded | 345.0 ms | 991.2 MiB | 453.7 ms | 979.8 MiB |
| Apple Container, fresh VM | 730.6 ms | 687.5 MiB | 882.4 ms | 687.7 MiB |

All 164 launches passed in the final four-way comparison, with 20 screenshot timings, 15 DOM timings and three separate footprint measurements per workload and platform. The final build used less peak memory and completed headless DOM sooner than the preceding release. The earlier screenshot improvement did not repeat in this batch. Against preloaded Apple Container the screenshot took 6.2% longer, headless DOM completed 8.7% sooner, and peak footprints were 38.6% and 43.3% lower. The screenshot needs another 18.0 ms to reach 101% of this Apple baseline. The CSV includes all 323 measurements under `combined-`, `iorepeat-` and `iofinal-`.

### Address-bar renderer activity during startup

Chromium startup traces show two address-bar documents loading in the same renderer during a default launch. They are `chrome://omnibox-popup.top-chrome/` and its `omnibox_popup_aim.html` document. The calculator loads in a separate renderer. This occurred on both Kykeon and preloaded Apple Container. Guest PIDs vary across launches, so the navigation URL identifies the renderer more reliably than the process number alone.

Single-flag traces on Chromium 156 showed that disabling `WebUIOmniboxPopup` removed the first address-bar navigation and disabling `WebUIOmniboxAimPopup` removed the second. A trace with both disabled contained only the calculator navigation. The similarly named flags with a leading `k` left both address-bar navigations present in four Kykeon traces.

| Screenshot configuration | Kykeon | Preloaded Apple Container | Kykeon peak footprint | Apple peak footprint |
|---|---:|---:|---:|---:|
| Default Chromium | 396.4 ms | 272.3 ms | 615.1 MiB | 990.8 MiB |
| Both address-bar features disabled | 336.0 ms | 205.6 ms | 602.6 MiB | 964.1 MiB |

The test rotated four cases, with 16 timing runs and three separate footprint runs per case. Both platforms ran the same browser flags for each configuration, and all 76 runs verified the full calculator screenshot. Removing the two navigations saved 60.4 ms on Kykeon and 66.8 ms on Apple, leaving a larger absolute platform gap (130.4 ms against 124.1 ms). The control establishes that the address-bar work costs startup time on both platforms. It does not explain the remaining difference. This test did not exercise interactive address-bar behavior. The release retains Chromium's defaults. Trial names start with `popcontrol-` for this comparison and `nativebox-` for the earlier flags with a leading `k`.

A direct release recheck after the address-bar control used default Chromium settings and rotated only Kykeon and preloaded Apple. All 80 runs passed. Across 17 timing runs per workload and platform, screenshot medians were 388.9 and 345.9 ms (Kykeon 12.4% slower), and headless DOM medians were 542.5 and 460.3 ms (17.9% slower). Three separate footprint measurements per case gave 621.2 and 991.0 MiB for screenshots, and 554.0 and 983.6 MiB for headless DOM. The previous four-way series had put Kykeon's headless DOM ahead. The timing advantage did not reproduce. The CSV contains the direct comparisons under `releaserepeat-`.

### Descriptor lookup during headless child startup

A traced Chromium child opened `/proc/self/fd` and called `fstatat` on the name `0` through that directory descriptor. The guest reported `ENOENT` even though the child held descriptor zero. Chromium logged a fatal error in `proc_util.cc`. The parent could still serialize the correct DOM and exit successfully.

Revision `d4249a7` resolves a canonical numeric name in that held directory against the caller's descriptor table and reuses the guest's `fstat` implementation. A regression test that failed with `ENOENT` on the previous build now checks live descriptor metadata and the error for a closed descriptor. The runtime and both exec probes passed with normal and forced block extents. The standard JavaScript guest produced the expected DOM and exited successfully.

| Platform | Verified screenshot | Peak footprint | Headless DOM | Peak footprint |
|---|---:|---:|---:|---:|
| Kykeon, previous release | 385.4 ms | 620.3 MiB | 442.0 ms | 581.4 MiB |
| Kykeon, descriptor lookup fixed | 399.5 ms | 636.8 MiB | 499.0 ms | 573.7 MiB |
| Apple Container, preloaded | 379.5 ms | 990.5 MiB | 465.2 ms | 978.0 MiB |
| Apple Container, fresh VM | 758.4 ms | 685.8 MiB | 925.4 ms | 687.5 MiB |

All 164 workload verifications passed. The child logged the fatal descriptor lookup error in 15 of 18 headless launches on the previous build and zero of 18 on the fixed build. Each platform had 20 screenshot timings, 15 DOM timings and three separate peak measurements per workload. The fixed guest took 5.3% longer for the screenshot and 7.3% longer for DOM than preloaded Apple. Its peak footprints were 35.7% and 41.3% lower. Fixing the child startup failure did not reduce overall launch time in this comparison. The CSV contains these measurements under `fdstat-`.

### Address-bar work in headless DOM mode

Three of six headless Chromium startup traces recorded navigations to both address-bar popup pages in addition to the calculator and Chromium's headless command page. In 36 separately instrumented launches, the fastest twelve reached DOM output in a median 386.3 ms and the slowest twelve in 523.6 ms. Before emitting the DOM, child processes that registered a thread named `Compositor` accounted for a median 8,226.5 syscalls in the faster group and 14,745 in the slower group. Those totals include the page renderer.

Revision `2f7f8c9` passes `--disable-features=WebUIOmniboxPopup,WebUIOmniboxAimPopup` in the headless calculator launcher and Linux comparison. In 16 interleaved timings per configuration, Kykeon's headless median fell from 507.1 to 383.1 ms (24.5%). Preloaded Apple's fell from 470.3 to 362.9 ms (22.8%). The separate peak footprint measurements fell from 563.2 to 553.7 MiB on Kykeon and from 980.8 to 960.7 MiB on Apple. Every launch returned the expected DOM with a successful exit. The headful workload continues to use the default address-bar UI.

| Platform | Verified screenshot | Peak footprint | Headless DOM | Peak footprint |
|---|---:|---:|---:|---:|
| Kykeon | 373.1 ms | 634.4 MiB | 384.7 ms | 554.3 MiB |
| Apple Container, preloaded | 343.1 ms | 992.5 MiB | 367.9 ms | 960.7 MiB |
| Apple Container, fresh VM | 726.2 ms | 681.4 MiB | 844.0 ms | 658.0 MiB |

The independent three-platform comparison used 20 timings and three separate footprint measurements for each workload and platform. All 138 launches passed. The screenshot took 8.7% longer and DOM took 4.6% longer on Kykeon than on preloaded Apple. Kykeon's peak footprints were 36.1% and 42.3% lower. The CSV contains the 76 control launches under `headpopup-` and the 138 independent measurements under `popupfinal-`.

### Instruction-cache maintenance after fork

Revision `7f1f89e` switches to a single local instruction-cache invalidation when synchronizing at least 128 KiB of contiguous immutable snapshot frames on the single-vCPU guest. The final comparison interleaved 20 timings and three separate peak physical footprint measurements for each workload and configuration. All 184 launches passed.

| Platform | Verified screenshot | Peak footprint | Headless DOM | Peak footprint |
|---|---:|---:|---:|---:|
| Kykeon, previous build | 374.7 ms | 637.6 MiB | 363.1 ms | 554.2 MiB |
| Kykeon, revised cache maintenance | 351.7 ms | 655.8 MiB | 353.9 ms | 557.2 MiB |
| Apple Container, preloaded | 335.9 ms | 990.2 MiB | 338.8 ms | 960.4 MiB |
| Apple Container, fresh VM | 713.3 ms | 684.2 MiB | 746.7 ms | 658.3 MiB |

Against preloaded Apple, the revised build took 4.7% longer for the screenshot and 4.5% longer for headless DOM. Peak footprint was 33.8% lower for the screenshot and 42.0% lower for DOM. The CSV includes the threshold sweep under `icache-`, the independent candidate comparison under `icinvalidate-`, and the final release comparison under `cachefinal-`.

### Comparing immutable fork pages

An experimental AArch64 routine compares all 4 KiB of two pages in 128-byte groups and returns on the first differing group. A native check flipped each of the 4,096 byte positions individually and detected every mismatch. The initial guest trial compared the existing implementation, the new comparison, a different sample hash, and both changes together. The separate hash change showed no consistent benefit.

| Build | Screenshot | Headless DOM | Screenshot peak | DOM peak |
|---|---:|---:|---:|---:|
| Release in assembly trial | 404.7 ms | 375.9 ms | 625.4 MiB | 557.7 MiB |
| Assembly comparison | 369.0 ms | 374.3 ms | 625.3 MiB | 557.9 MiB |
| Preloaded Apple in assembly trial | 345.7 ms | 372.4 ms | 992.7 MiB | 960.0 MiB |
| Release in intrinsics trial | 382.8 ms | 365.5 ms | 632.3 MiB | 556.5 MiB |
| NEON intrinsics comparison | 404.8 ms | 366.2 ms | 662.8 MiB | 557.8 MiB |
| Preloaded Apple in intrinsics trial | 366.8 ms | 345.7 ms | 989.5 MiB | 960.6 MiB |

Each three-way trial used 20 timings and three separate physical footprint measurements per cell. The assembly version finished the screenshot faster than the release in 14 of 20 paired rounds. The C intrinsics version did so in seven of 20. All 396 launches across the sweep and two trials passed. The CSV tags are `snapvector-`, `snapverify-`, and `neonverify-`. Both implementations remain experimental.

Eight instrumented screenshot launches also measured time spent inside the host's user-memory zero handler between starting Xvfb and verifying the frame. The medians were 885.5 calls, 545.7 MiB requested and 2.69 ms inside the handler per launch. The measurement excludes VM exits and the cost of touching discarded pages later.

### Guest memory clearing and context switches

A free-range allocator that visits contiguous runs without building intermediate lists matched the original allocator on every queried allocation address and free-range decision during a checked screenshot and headless launch. Its timing medians in a separate 138-launch comparison were 363.5 ms for the screenshot and 353.4 ms for DOM, versus 355.2 and 352.4 ms for the release. A context-switch experiment skipped writes to FPCR and FPSR when the saved values already matched. Parent and child processes preserved distinct rounding modes and status flags across 200 pipe round trips. The browser comparison gave 392.9 and 358.6 ms versus 360.7 and 360.8 ms for its release control.

The release asks the host to zero guest buffers of 64 KiB or larger. In a 90-launch sweep, raising that threshold to 256 KiB moved the screenshot median from 404.2 to 399.7 ms and DOM from 356.5 to 350.8 ms. Larger requests still went to the host and smaller requests used the existing guest memset. A subsequent comparison ran all 24 launch orders of four configurations once per workload, followed by four separate footprint rounds. All 224 launches passed.

| Configuration | Screenshot | Peak footprint | Headless DOM | Peak footprint |
|---|---:|---:|---:|---:|
| Kykeon release | 359.6 ms | 622.5 MiB | 357.6 ms | 557.7 MiB |
| Kykeon, 256 KiB threshold | 353.5 ms | 610.8 MiB | 357.5 ms | 558.3 MiB |
| Kykeon, threshold plus assembly page comparison and conditional FP register writes | 361.4 ms | 641.2 MiB | 354.3 ms | 558.1 MiB |
| Apple Container, preloaded | 337.2 ms | 990.0 MiB | 345.7 ms | 960.6 MiB |

The threshold alone improved the screenshot median by 6.1 ms in the balanced comparison. Its DOM median was within 0.1 ms of the release. The source data are under `firstrun-`, `fpstate-`, `zerosize-`, and `comborun-`.

### Host-page boundaries in the guest copy loop

A diagnostic HVF tender interrupted the vCPU every 750 microseconds and recorded the instruction pointer, return address, source and destination registers. Ten screenshot launches and ten headless launches passed. The counts below cover samples between browser-workload launch and the verified frame or DOM output. For archive reads the caller was `lx_poke_ba`. For new immutable fork frames it was `snap_intern`.

| Workload | Copy caller | First-store samples at a 16 KiB boundary / all first-store samples | First-load samples at a 16 KiB boundary / all first-load samples |
|---|---|---:|---:|
| Screenshot | Archive read | 151 / 151 | 60 / 132 |
| Screenshot | Fork snapshot | 62 / 62 | 0 / 47 |
| Headless DOM | Archive read | 153 / 154 | 51 / 119 |
| Headless DOM | Fork snapshot | 68 / 68 | 0 / 77 |

The loop copies 64 bytes per iteration. Only seven of the 305 archive-read store samples were at the start of the copy, while 304 were at a host-page boundary. This concentration points to destination page residency or address translation as a source of cost. The sampler records interrupted instructions and addresses. Counting actual stage-2 faults would require an independent fault counter.

A separate host-side experiment issued `MADV_WILLNEED` on the read-only root archive before starting the guest. Across 12 timing runs per case, elapsed time measured from the host rose from 643.5 to 695.4 ms for the screenshot and from 599.2 to 654.7 ms for headless DOM. The screenshot timer inside the guest moved from 407.7 to 407.9 ms and DOM from 377.5 to 376.1 ms. Eager archive read-ahead did not recover the time seen at destination page boundaries.

### Independent check of the 256 KiB zeroing threshold

A second 224-launch comparison included fresh Apple VMs and used a different ordering of the 24 timing rounds. Each configuration occupied each position six times per workload. Four additional rounds measured peak physical footprint. All launches passed.

| Platform | Verified screenshot | Peak footprint | Headless DOM | Peak footprint |
|---|---:|---:|---:|---:|
| Kykeon, 64 KiB threshold | 363.7 ms | 638.7 MiB | 380.4 ms | 558.4 MiB |
| Kykeon, 256 KiB threshold | 354.8 ms | 627.0 MiB | 385.7 ms | 553.3 MiB |
| Apple Container, preloaded | 350.6 ms | 990.3 MiB | 374.4 ms | 960.2 MiB |
| Apple Container, fresh VM | 730.6 ms | 685.6 MiB | 864.4 ms | 658.1 MiB |

The 256 KiB threshold improved the screenshot median by 8.9 ms and lowered its peak footprint by 11.7 MiB in this comparison. Headless DOM took 5.3 ms longer than the 64 KiB build and used 5.1 MiB less. Relative to preloaded Apple, the 256 KiB build took 1.2% longer for the screenshot and 3.0% longer for DOM, with 36.7% and 42.4% lower peak footprint respectively. In the previous balanced comparison its gaps were 4.8% and 3.4%. The independent comparison is recorded under `zerofinal-` in the CSV.

### Remembering archive offsets during fork

The guest recorded file offsets in a table indexed by the low bits of a physical page number. Two pages 128 MiB apart occupied the same slot. When the second displaced the first, a later fork could allocate and copy a private snapshot even if the first page still matched the archive. Six diagnostic launches of each workload compared the displaced pages with the archive. Before the verified frame, a median 11,895 page comparisons found a match whose hint had been lost. Before DOM output the median was 26,682. These are page visits across forks and may include repeat visits to a page.

The revised index allocates offset storage on the first read into each 2 MiB band. At fork, the guest still compares all 4 KiB before borrowing immutable archive data. A modified page gets a private snapshot. The initial 90-launch sweep compared the original index, a single full-size offset array, and the banded index.

| Workload and comparison | Previous Kykeon | Revised Kykeon | Preloaded Apple | Revised Kykeon / Apple peak footprint |
|---|---:|---:|---:|---:|
| Screenshot, 20 timing rounds | 379.0 ms | 359.3 ms | 353.7 ms | 639.8 / 989.1 MiB |
| Screenshot, 24 timing rounds | 415.0 ms | 391.0 ms | 388.5 ms | 626.6 / 990.0 MiB |
| Headless DOM, 20 timing rounds | 391.1 ms | 381.2 ms | 380.1 ms | 533.3 / 960.2 MiB |
| Headless DOM, 24 timing rounds | 387.2 ms | 390.0 ms | 373.4 ms | 534.1 / 960.3 MiB |

The first comparison included aligned archive variants and five separate footprint rounds. The repeat used every launch order of four configurations once per workload, followed by four footprint rounds. All 564 launches across the sweep and the two comparisons passed. The revised build saved 19.7 and 24.0 ms on the screenshot. It saved 9.9 ms on DOM in the first comparison and took 2.8 ms longer in the repeat. The largest slowdown relative to preloaded Apple was 1.6% in the first comparison and 4.5% in the repeat. The CSV uses the tags `originwide-`, `origincheck-`, and `originrepeat-`.

### Skipping fork ranges with complete backing records

A namespace fork first transfers the deferred ELF segments into the child's address space. A subsequent scan of overlapping ranges checked each child's backing record again. The runtime now records whether the first pass populated every slot in each segment. It can then enumerate a contiguous run in the parent and skip that part of the child's scan. A segment containing a hole still takes the ordinary per-page path. The initial transfer still inspects the parent's current mappings and protections.

| Workload and batch | Previous Kykeon | Revised Kykeon | Preloaded Apple | Revised Kykeon / Apple peak footprint |
|---|---:|---:|---:|---:|
| Screenshot, first | 429.8 ms | 409.7 ms | 408.8 ms | 645.8 / 989.4 MiB |
| Screenshot, repeat | 409.0 ms | 411.2 ms | 403.4 ms | 630.6 / 990.9 MiB |
| Headless DOM, first | 402.7 ms | 397.5 ms | 396.0 ms | 534.6 / 960.8 MiB |
| Headless DOM, repeat | 431.4 ms | 431.8 ms | 422.2 ms | 534.0 / 960.5 MiB |

Each batch ran all 24 launch orders of the previous kernel, revised kernel, an earlier prototype, and preloaded Apple once per workload. Each configuration then ran four separate footprint trials per workload. The first batch met the 1% startup target for both workloads. The repeat missed it for both. Compared with the previous kernel, the revised kernel saved 20.1 ms on the screenshot and 5.2 ms on DOM in the first batch. It took 2.2 ms and 0.5 ms longer respectively in the repeat.

The CSV includes the initial prototype trials under `completeseg-` and `segrepeat-`, and the two batches above under `segentry-` and `segconfirm-`. In the latter two batches `candidate` checks at range entry and `prior` also checks within each scan. All 810 launches passed the workload checks.

### Archive copying and bulk page metadata

Sampling the committed fork-range kernel at 750 µs intervals across 12 launches per workload put 736 of 6,008 screenshot samples and 605 of 4,936 DOM samples in the guest copy routine. Copies from a file buffer into guest memory accounted for 460 and 412 of those samples, respectively. The intervals end at the verified frame or the emitted DOM.

A prototype sent large copies from the mapped archive through the existing HVT block-read operation so the host could fill the same physical destination. All 224 launches completed. With a 1 MiB threshold, the screenshot took 425.5 ms against 415.4 ms on the release. Headless DOM took 424.4 ms on both. Peak VM-process footprint rose from 636.1 to 758.6 MiB for the screenshot and from 533.4 to 647.7 MiB for DOM. Lowering the threshold to 64 KiB raised the peaks further, to 789.5 and 704.9 MiB. These experiments used the standard archive, tender and browser arguments.

| Guest runtime experiment | Screenshot, experiment / release | Headless DOM, experiment / release | Timing rounds per configuration |
|---|---:|---:|---:|
| Check eight inherited file-page descriptors together | 407.3 / 427.4 ms | 417.3 / 420.0 ms | 18 |
| Fill archive origin entries a band at a time | 410.9 / 419.5 ms | 433.9 / 440.6 ms | 24 |
| Skip zeroing page tables immediately overwritten in full | 440.5 / 419.5 ms | 443.3 / 440.6 ms | 24 |

The two 24-round guest experiments shared a batch. Preloaded Apple took 408.5 ms for the screenshot and 418.8 ms for DOM. Separate footprint rounds gave 615.8 and 534.0 MiB for the band fill, compared with 626.4 and 533.6 MiB for the release. The CSV records the eight-descriptor comparison under `leafcheck-`, the band and page-table comparisons under `bulkfill-`, and the host-copy comparison under `hostarchive-`.

### Where the slower screenshot launches spent time

In three batches, a quarter or fewer of the Solo5 screenshot timings exceeded 500 ms. In the 24-round band-fill batch, the 54 faster timings had medians of 407.8 ms and 34,460 system calls. The 18 slower timings had medians of 609.6 ms and 44,323 system calls. Counts cover the whole guest invocation. An additional 30 launches counted calls by executable in 25 ms intervals through the verified frame. The five slow launches took a median 590.9 ms against 399.5 ms for the other 25. The shell and keyboard compiler last ran in the same interval in both groups. Chromium continued to issue calls later. The largest median increases were 1,186 clock reads via `gettimeofday`, 1,181 `recvmsg` calls, 1,091 epoll waits and 1,013 futex calls. This locates the extra activity without establishing which event the page was waiting for.

A macOS VM-process sampling check captured both workload markers on five Solo5 and eight Apple launches. In each observed interval, the reported performance-core share rounded to 99.9–100.0%, and all classified CPU time was at legacy QoS on both platforms. This check found no performance-core placement difference to explain the gap.

| Experiment | Screenshot, experiment / release / preloaded Apple | Headless DOM, experiment / release / preloaded Apple |
|---|---:|---:|
| Fill archive origins by band and check file-backed page-table entries in groups of eight during fork | 414.5 / 425.9 / 421.2 ms | 434.5 / 434.5 / 413.4 ms |
| Filter non-socket descriptors before pathname endpoint lookup and hash packet endpoints by creator PID | 401.8 / 415.9 / 413.9 ms | 418.1 / 418.4 / 409.4 ms |
| Index the immutable syscall catalog by number | 456.3 / 431.1 / 427.6 ms | 445.7 / 436.6 / 417.5 ms |

The first two comparisons used 24 timing rounds and four footprint rounds per workload and configuration. The catalog comparison used 18 timing and three footprint rounds. All 574 launches passed. The CSV prefixes are `forkbulk-`, `sockindex-` and `sysindex-`.

### CPU time in clone and mmap

Seven diagnostic launches per workload timed the synchronous portion of syscall dispatch. The combined time in clone and mmap had a median of 89.8 ms through the screenshot and 83.6 ms through the headless run. The counter excluded time spent inside nested syscall dispatches and stopped when a handler returned its promise. Later work after an asynchronous wait falls outside the interval. In a separate ten-launch sample per workload, 1,133 of 1,659 screenshot user-mode samples and 1,132 of 1,516 DOM user-mode samples landed in the Chromium executable. The guest dynamic linker and libc accounted for another 424 and 324 samples respectively. These user-mode samples exclude time in the guest kernel.

Three comparisons tested reducing allocations or lookups in the guest runtime. Combining the socket lookup and eight-page fork checks gave 422.9 ms for the screenshot and 435.9 ms for DOM, against 402.7 and 436.2 ms on the release. Changing Lwt's context-key storage to use typed immutable values on its own gave 468.1 and 442.1 ms, against 459.9 and 452.8 ms. Constructing the syscall handler chain once gave 424.7 and 408.1 ms, against 412.5 and 409.4 ms. None improved both medians in its comparison.

In the handler-chain batch, the release and preloaded Apple took 412.5 and 408.1 ms for the screenshot, with peak footprints of 624.8 and 988.9 MiB. Headless DOM took 409.4 and 405.2 ms, with peaks of 534.6 and 960.6 MiB. The release timing gaps were 1.08% and 1.04% using the unrounded medians. The CSV prefixes are `combocheck-`, `lwtkeys-` and `syschain-`. All 476 launches passed.

### File mappings and fork snapshots

In seven diagnostic launches per workload, private fixed executable file mappings (flags `0x812`, protection `0x5`) took a median of 24.1 ms through screenshot-process exit and 20.7 ms through headless-process exit. The largest individual file-mapping totals were about 4 ms for Chromium's resources.pak and 2 ms for icudtl.dat. Separately, guest markers around fork snapshot processing attributed 27.6 ms before the screenshot and 38.5 ms before DOM output to processing the parent's low mappings and break range.

Six further launches checked whether the archive reader copied identical bytes back to the same low physical page. Between 58,855 and 66,866 full pages were copied per launch. Between 705 and 1,146 had an existing hint for the same archive offset. None of those hinted pages contained the expected 4 KiB at copy time. Reusing the destination on the strength of that hint would produce incorrect file contents.

A separate 224-launch comparison exercised a direct syscall exception handler alone and in combination with a preconstructed handler chain. All workloads passed. Medians over 24 timing rounds were 419.2 and 450.0 ms for direct dispatch (screenshot and DOM), 439.9 and 447.8 ms for the combination, 415.5 and 449.1 ms for the release, and 410.8 and 426.6 ms for preloaded Apple. Over four separate footprint rounds, release medians were 644.7 and 533.9 MiB against 989.3 and 960.6 MiB on Apple. The CSV prefix is `directcall-`.

### Reusing verified fork frames

An 8,192-slot cache remembered the last immutable frame produced from a writable low physical page. Reuse required a full 4 KiB content comparison and a new reference from the child. Releasing the last reference removed the cache entry. The guest runtime checks passed with both the mapped archive and forced block extents. An additional check kept two children alive across a parent write outside the hash sample. Each saw the byte value present at its own fork. The offline JavaScript check also produced 42 and exited successfully.

| Comparison | Screenshot, cache / release / preloaded Apple | Headless DOM, cache / release / preloaded Apple |
|---|---:|---:|
| Initial | 402.7 / 420.6 / 418.5 ms | 413.7 / 418.8 / 409.6 ms |
| Repeat | 404.8 / 403.7 / 388.8 ms | 409.4 / 411.7 / 392.8 ms |

Each comparison used 24 timings and four separate peak measurements per case and workload. Cache peaks in the repeat were 625.1 and 534.7 MiB, against 991.7 and 960.2 MiB on Apple. The initial screenshot speedup did not repeat. Expanding the cache to 65,536 slots in the first comparison gave 434.7 and 418.8 ms. Checking the sample before comparing the full page in the second gave 402.4 and 408.8 ms. Both experiments remain off the release. All 448 launches passed under the CSV prefixes `sourceframe-` and `sourcecheck-`.

Two independent experiments each used 18 timings and three separate peak measurements per case and workload. Storing page descriptors inside their owning slab took 425.0 and 391.0 ms, against 406.2 and 383.9 ms for the release. Directly interpreting mapping actions took 387.4 and 389.1 ms, against 376.4 and 393.9 ms for the release. The CSV prefixes are `framemeta-` and `mapaction-`. All 252 launches passed.

### Where fork snapshots spend time

Three instrumented launches per workload classified individual snapshots by their backing. The table gives median page counts and elapsed time inside that part of the guest kernel. A page can be visited at more than one fork. The last two rows split time spent inside the interning routine for the preceding row and should not be added to it.

| Snapshot operation | Screenshot pages | Screenshot time | DOM pages | DOM time |
|---|---:|---:|---:|---:|
| Match a writable page to its original archive bytes | 56,532 | 7.54 ms | 77,605 | 11.16 ms |
| Supply a zero frame | 45,575 | 8.19 ms | 48,230 | 7.92 ms |
| Acquire an existing nonzero read-only frame | 14,225 | 0.46 ms | 14,225 | 0.47 ms |
| Intern private nonzero data and install its leaf | 22,589 | 10.23 ms | 32,768 | 15.71 ms |
| ↳ Find identical data in an existing frame | 360 | 0.11 ms | 563 | 0.27 ms |
| ↳ Allocate and populate a new immutable frame | 22,229 | 6.25 ms | 32,205 | 9.85 ms |

One prototype reused page-table pointers across contiguous identity-mapped archive pages. Each page retained its own source-permission, byte-equality and destination-ownership checks. In 18 timing rounds it took 412.9 ms for the screenshot and 415.1 ms for DOM, versus 425.2 and 413.6 ms for the release. In a separate 24-round comparison the same prototype took 366.5 and 354.1 ms, the release took 368.2 and 359.9 ms, and preloaded Apple took 355.2 and 354.3 ms. The prototype's peaks were 636.5 and 534.3 MiB against 991.5 and 960.4 MiB on Apple. Replacing only its page comparison with a full-page SIMD reduction gave 362.6 and 362.8 ms. All 350 launches passed. The CSV prefixes are `forkarchive-` and `filewide-`.

### Clearing anonymous allocations once

A prototype cleared each eligible identity-mapped allocation once before publishing it and retained the usual clearing path for fixed and translated mappings. It ran 524–525 times per screenshot and 427 times per headless launch in six instrumented runs. The inspected ranges already contained zeros before the release's final clear. Only 28–29 MiB per screenshot and 2.9 MiB per DOM run had been marked dirty in the allocator. The prototype still cleared the whole allocation. Repeated allocations, writes, partial unmaps and byte-for-byte zero checks passed on both the normal archive and forced block extents.

| Comparison | Screenshot, prototype / release / preloaded Apple | Headless DOM, prototype / release / preloaded Apple |
|---|---:|---:|
| Initial, 18 timings per case | 412.9 / 420.9 / 393.9 ms | 366.2 / 372.4 / 375.9 ms |
| Repeat, 24 timings per case | 359.2 / 355.4 / 344.5 ms | 351.3 / 349.7 / 347.7 ms |

In the repeat, prototype peak footprints were 621.0 and 524.8 MiB against 990.5 and 960.4 MiB for Apple. Combining the change with batched archive-page checks took 360.9 and 352.2 ms. Neither change recovered the initial timing improvement in that batch. The release retains its existing allocator. All 350 launches passed under the CSV prefixes `anononce-` and `anonrepeat-`.

### Release variability across matched comparisons

Eighteen completed comparisons from `leafcheck-` through `anonrepeat-` ran the same release kernel and preloaded Apple control. Each platform contributed 384 timing runs per workload. Taking the median across the 18 within-batch percentage differences puts Kykeon 1.14% slower for the screenshot and 4.46% slower for DOM. Seven batches met the 1% timing target for the screenshot, three for DOM, and one for both. Pooling all runs puts the screenshot's 90th percentile at 614.6 ms for Kykeon and 431.1 ms for Apple. The corresponding DOM values were 459.8 and 437.8 ms.

Of the 384 release screenshots, 85 exceeded 500 ms. The median was 610.8 ms in those runs and 402.9 ms in the other 299. Every run logged four renderer OOM-score adjustment attempts and ten D-Bus object-proxy errors before the verified frame. Relative to the first Chromium error, the last renderer adjustment came at 151.9 versus 150.1 ms, and the last D-Bus object-proxy error at 237.7 versus 235.1 ms, in the slower and faster groups. Those intervals differed by less than 3 ms between groups despite a 207.9 ms difference in median frame time. These timestamps cover the logged interval, excluding both browser work before the first error and presentation after the last.

### Page permissions and virtual address reservations

Two interleaved comparisons each ran 24 timing and four separate peak-footprint trials per workload and case. Both used the same release kernel. All 448 launches passed.

| Guest change | Screenshot median (ms) | Headless DOM median (ms) |
|---|---:|---:|
| First comparison, release / preloaded Apple | 352.1 / 338.5 | 341.8 / 351.8 |
| Read both permission flags in one lookup | 348.1 | 343.3 |
| Also cache the most recent disjoint permission span | 350.8 | 334.7 |
| Second comparison, release / preloaded Apple | 352.0 / 338.7 | 344.5 / 348.8 |
| Cache the most recent successful reservation lookup | 368.5 | 343.9 |
| Combine reservation and permission caches | 352.4 | 345.8 |

The reservation cache cost 16.5 ms on the screenshot. Combining the caches also gave no startup improvement across both workloads. The permission cache alone merits an independent repeat. In its first comparison the guest peaked at 623.8 MiB for the screenshot and 530.3 MiB for DOM versus 990.5 and 959.9 MiB for Apple.

### Vectorized zero-page checks during fork

Replacing the scalar zero-page check with four vector accumulators took 365.0 ms for the screenshot and 349.3 ms for DOM. Combining it with batched archive-page checks took 355.25 and 348.75 ms. The release took 363.8 and 350.8 ms. Preloaded Apple took 351.6 and 352.1 ms. Each median covers 24 timing runs. Over four separate footprint measurements per case, the combined prototype used 630.3 and 531.0 MiB against 990.8 and 960.2 MiB for Apple. All 224 launches passed under the CSV prefix `zeroframe-`. The combined prototype was 1.04% slower than Apple on screenshots and 0.95% faster on DOM in this comparison.

### System calls during the screenshot delay

Across 432 release screenshots from `leafcheck-` through `highres-`, 90 took over 500 ms. The guest reported a median of 44,749 system calls in these runs versus 34,902.5 in the other 342. Time between the frame measurement and guest completion differed by only 0.1 ms between the groups (2.3 and 2.2 ms).

An earlier diagnostic recorded syscall counts in 25 ms intervals for 30 screenshots, five of which exceeded 500 ms. In successive 100 ms intervals from startup through 400 ms, Chromium made median counts of 3,948, 9,090, 8,674 and 8,928 calls in the faster group versus 3,948, 9,145, 8,498 and 8,599 in the slower group. In the next two intervals Chromium made 6,296 and 2,670 calls in the slower group. Together these measurements locate additional Chromium activity late in startup. They cannot determine whether that activity causes the frame delay.

### Locating the screenshot delay within navigation

In 48 Kykeon launches with JavaScript timing markers, seven screenshots exceeded 500 ms. The largest difference lay between the end of the local HTML response and entry into its inline script. The following are independent phase medians in milliseconds. The 24 interleaved Apple launches used the same instrumented page, Xvfb launcher, and frame verifier. All 72 frames passed. [Per-launch measurements](renderer-startup.csv) use the prefix `tailnav-`.

| Platform and group | Launch to navigation | Navigation to response end | Response end to script entry | Script entry to last draw command | Last draw to verified pixels | Total |
|---|---:|---:|---:|---:|---:|---:|
| Kykeon, 41 frames at or below 500 ms | 194.0 | 53.2 | 59.2 | 3.2 | 51.1 | 360.4 |
| Kykeon, seven frames over 500 ms | 192.4 | 62.2 | 241.2 | 2.2 | 32.2 | 529.6 |
| Preloaded Apple, all 24 frames | 132.1 | 43.1 | 29.0 | 7.2 | 56.3 | 270.1 |

### Fork page-table traversal and frame alignment

Reusing both leaf page-table pointers and the child record array throughout each generic fork snapshot run took 374.9 ms for the screenshot and 346.2 ms for DOM. The release took 356.5 and 348.2 ms, and Apple took 308.4 and 354.0 ms. The prototype also increased the screenshot peak from 622.9 to 656.9 MiB. All 126 launches passed under the prefix `snapshotwalk-`.

Three instrumented launches per workload examined copies into newly allocated immutable frames. For the screenshot, a median 18,088 of 22,654 copied pages belonged to contiguous source and destination runs at least 64 KiB long. Only 5,400 pages belonged to 64 KiB or larger bodies aligned at both ends to the host's 16 KiB page size. For DOM the corresponding counts were 27,027 of 32,889 and 5,500. This limits how much of the existing copy stream a host-page copy primitive could handle without changing frame placement. Separately, the vector zero-page check detected every single-bit modification in a 4 KiB page at both boundaries of a guard-paged host allocation.

### Repeat comparisons and release decision

The page-permission cache took 370.4 and 357.3 ms in its independent repeat, against 367.3 and 357.2 ms for the release. Its first speedup did not repeat. The vector zero check combined with batched archive leaves took 365.7 and 358.8 ms, against 370.5 and 360.5 ms for the preceding release. Preloaded Apple took 348.15 and 349.25 ms. The combination improved both workloads in both comparisons and is included in revision `b78e50e`. In the repeat it remained 5.04% slower than Apple for screenshots and 2.73% slower for DOM. Its median peak footprints were 627.0 and 534.2 MiB, compared with 989.3 and 960.4 MiB on Apple. Each repeat ran 18 timings and three separate footprint measurements per case and workload. All 252 launches passed under the prefixes `permrepeat-` and `zerobandrepeat-`. The fork change also passed all three guest runtime and executable-mapping probes with normal and forced block extents.

An additional 80 Kykeon launches combined page timing markers with sampled kernel syscall counts. Nine frames exceeded 500 ms. Four of those spent 219–250 ms between the local response ending and the inline script starting. The other five spent 201–215 ms after draw submission before frame verification. Across the 71 faster launches the median durations for those stages were 59 and 48 ms. The probes alter scheduling and observe both delay patterns. The 48-launch page-only diagnostic above found the pre-script delay in every slow frame.

### Rebuilt fork optimization

The committed kernel and the previously tested prototype had identical bytes in every loadable ELF segment. The rebuilt guest passed the three runtime probes with each archive mode. Its standard launcher returned `<output>42</output>` and exited successfully.

| Workload | New / previous / Apple, initial rebuild (ms) | New / previous / Apple, independent repeat (ms) |
|---|---:|---:|
| Verified screenshot | 381.95 / 372.85 / 345.60 | 361.20 / 359.85 / 345.40 |
| Headless DOM | 358.75 / 358.30 / 354.65 | 356.90 / 354.80 / 349.65 |

Each comparison used 24 interleaved timings and three separate footprint measurements per case and workload. On the repeat the new kernel peaked at 652.2 MiB for the screenshot and 527.4 MiB for DOM, versus 990.9 and 960.2 MiB on Apple. The two earlier prototype comparisons showed improvements over the previous kernel on both workloads. Those improvements did not reproduce in the two rebuild batch medians. Comparing new and previous runs within each of the 90 rounds across all four comparisons, the new kernel had a 3.4 ms lower median paired screenshot time and a 1.3 ms lower median paired DOM time. The performance advantage over the preceding kernel remains uncertain. All 324 rebuild launches passed under the CSV prefixes `bandrelease-` and `bandconfirm-`.

A separate 224-launch experiment on the preceding kernel changed compiler flags only for Kykeon's C stubs. The existing flags took 365.45 and 344.90 ms for screenshot and DOM. Scheduling instructions for Apple M4 took 369.45 and 356.35 ms. Switching from `-O2` to `-O3` took 361.25 and 354.45 ms. Neither improved both workloads. The CSV prefix is `stubtune-`.

### Socketpair endpoint lookup

The packet handler uses a weak-key table keyed by live socket objects. Its constant hash makes lookups compare multiple keys. A 128-slot cache uses the file descriptor number to select a slot, then checks the live object identity before reusing a registered endpoint. Descriptor reuse, collisions and aliases fall through to the full table as needed. The cache retains weak keys and caches only successful lookups.

| Comparison | Screenshot, cache / previous / Apple (ms) | Headless DOM, cache / previous / Apple (ms) |
|---|---:|---:|
| First, 18 timing rounds | 367.35 / 375.20 / 352.95 | 354.85 / 357.30 / 350.00 |
| Independent repeat, 24 timing rounds | 356.75 / 387.80 / 355.15 | 359.45 / 366.35 / 367.00 |

The cache peaked at 608.0 and 534.8 MiB in the first comparison, against 991.6 and 960.6 MiB on Apple. In the repeat it peaked at 626.85 and 534.25 MiB, against 990.85 and 960.25 MiB. A variant that also cached missing endpoints reduced key comparisons further, but took 364.55 and 359.60 ms in the repeat. All 350 launches passed under the prefixes `packetcache-` and `packetmiss-`. Both variants passed all three guest runtime probes with normal and forced block extents, including a test that replaces a live descriptor and sends distinct payloads through two colliding slot numbers.

In three instrumented headless launches the positive cache hit on 3,978 of 4,212, 4,301 of 4,547 and 4,207 of 4,443 descriptor probes. Independent full-table lookups of those same objects required 95,181 to 113,115 key comparisons per launch. The corresponding screenshot launches had 3,260 to 3,665 unregistered endpoint probes apiece, limiting the positive cache's hit rate there.

Separately, timing the full-page hash used after snapshot bucket promotion gave medians of 0.097 and 0.120 ms across three launches per workload. A 16-lane 32-bit digest reduced that to 0.059 and 0.076 ms. The measured saving was below 0.05 ms per launch. The release retains its existing hash.

### Endpoint release recheck and navigation commit timing

A fresh build of `ee43b1c` passed all six runtime and exec checks and the standard JavaScript launcher printed 42 with exit status zero. Over 24 timing runs per case it took 376.45 ms for the screenshot and 355.70 ms for DOM, against 379.50 and 354.05 ms for the previous release and 363.90 and 360.35 ms for Apple. Over three footprint measurements per case, the new build used 624.6 and 533.5 MiB, against 989.6 and 960.2 MiB on Apple. All 162 launches passed under the prefix `eprelease-`. An independent repeat with the same sample counts put the new build at 374.10 ms for screenshots and 371.80 ms for DOM, versus 372.90 and 370.15 ms on the previous build and 371.90 and 371.60 ms on Apple. The new build peaked at 640.2 and 527.0 MiB, versus 990.4 and 960.2 MiB on Apple. All 162 launches passed under `epconfirm-`. The startup gain over the previous kernel varied across the four comparisons.

A separate diagnostic on the preceding fork kernel enabled the loading and user-timing trace categories with a 2 MiB buffer. Fifteen of 16 Kykeon launches took more than 150 ms from the local response ending to the inline script starting. In those 15, the median time from response end to navigation commit end was 244.6 ms. Script entry followed 1.9 ms later. In four interleaved Apple launches, the corresponding medians were 26.6 and 6.3 ms. The address-bar renderer emitted a median of 150 loader-start events during the response-to-script interval in the delayed Kykeon runs and 17.5 on Apple. The trace identifies the renderer by its address-bar navigation URL. The event counts show concurrent work and cannot establish how long the calculator would have waited without it.

The [per-launch navigation measurements](navigation-commit.csv) match response timestamps to the calculator page's Navigation Timing because the initial document can reuse the same frame ID. Tracing increased the frequency of long response-to-script intervals compared with the page-only diagnostic. These trace durations are excluded from release benchmarks.

### When a newly created guest thread starts

Kykeon's synchronous call to start an asynchronous guest thread can run guest code before returning to its creator. Across three instrumented runs per workload, the slowest such call in each screenshot took 22.2–23.6 ms. For headless DOM the range was 8.2–9.1 ms. The measurements are inclusive of nested starts.

A prototype made a new thread yield once if the Lwt scheduler already had paused work. It started the thread immediately when the queue was empty. A second variant yielded on every start. Each timing median covers 24 runs and each peak covers four separate runs.

| Workload | Release / conditional yield / unconditional yield / Apple (ms) | Conditional peak / Apple peak (MiB) |
|---|---:|---:|
| Verified screenshot | 380.35 / 364.10 / 538.95 / 364.45 | 646.85 / 989.60 |
| Headless DOM | 364.75 / 363.75 / 382.20 / 365.80 | 531.15 / 960.40 |

The conditional variant saved 16.25 ms on the screenshot and 1.00 ms on DOM relative to the release. It met the 1% target in this initial comparison. The unconditional variant delayed the median screenshot by 158.60 ms. All 224 launches passed under the CSV prefix `spawnready-`.

### Reusing memory for large X11 socket reads

A prototype reused a 2 MiB scratch buffer when a scalar read could consume an entire queued pathname-stream payload of at least 512 KiB. Three instrumented screenshot runs used it eight or nine times each, moving 10,240,000–13,888,000 bytes. None of the three headless runs used it. In 18 interleaved timing runs per case the screenshot took 374.8 ms versus 385.8 ms for the release and 363.8 ms on Apple. DOM took 369.1, 366.6 and 365.95 ms respectively. Median prototype peak footprints were 629.6 and 526.5 MiB, versus 989.9 and 960.3 MiB on Apple, across three separate runs per case. All 126 launches passed under `scratchdrainab-`.

### X11 write buffers and scheduler confirmation

A prototype staged the accepted prefix of a large vectored write into reusable storage before publishing any data to the pathname-stream socket. A second variant shared that storage with large fully draining reads. Small writes kept their original path. Across 24 timings and four separate footprint measurements per case, all 224 launches passed under `streamstage-`.

| Workload | Release / staged writes / staged writes and reads / Apple (ms) | Combined peak / Apple peak (MiB) |
|---|---:|---:|
| Verified screenshot | 369.95 / 368.85 / 361.15 / 361.80 | 633.45 / 989.35 |
| Headless DOM | 367.65 / 365.65 / 363.50 / 368.50 | 534.80 / 960.05 |

The combined variant met the 1% target in this comparison. All three buffer variants passed the three guest runtime probes with normal and forced block extents. The stream test covered writes immediately around 64 KiB, empty vector elements, partial transfers, backpressure, byte ordering and exact read lengths.

In an independent repeat, yielding newly created guest threads only when other work was queued gave screenshot medians of 356.15 ms for the prototype, 371.55 ms for the release and 360.25 ms for Apple. DOM took 367.55, 361.45 and 361.00 ms respectively. The repeated screenshot improvement was 15.40 ms. The prototype exceeded the DOM target by 2.94 ms and used peak footprints of 617.5 and 529.7 MiB against 989.5 and 960.0 MiB on Apple. All 162 launches and the six guest runtime checks passed. The CSV prefix is `spawnrepeat-`.

Across 24 screenshot and 12 DOM diagnostics, the runtime timed each uninterrupted guest entry, including file faults that the native pager handled before returning to the scheduler. With other work already queued in Lwt at entry, median time above a 250 µs allowance summed to 0.94 ms per screenshot and 0.01 ms per DOM run. The longest such entry per launch had medians of 0.75 and 0.26 ms. This measurement excludes work becoming ready during an entry and time in the OCaml syscall handler after it returns.

### Direct scheduler comparisons

Revision `61e96c6` applies the conditional yield at guest thread startup. Two independent comparisons tested the candidate directly against preloaded Apple, with balanced, randomized platform order within each workload. The second comparison ran DOM first. Each platform contributed 48 timings and four separate peak-footprint measurements per workload in each batch. All 416 launches passed under `spawndirect-` and `spawnreverse-`.

| Batch | Screenshot, Kykeon / Apple (ms) | DOM, Kykeon / Apple (ms) | Screenshot peak, Kykeon / Apple (MiB) | DOM peak, Kykeon / Apple (MiB) |
|---|---:|---:|---:|---:|
| Screenshot first | 359.40 / 366.35 | 364.20 / 363.10 | 623.4 / 990.0 | 530.5 / 960.7 |
| DOM first | 370.60 / 359.70 | 364.75 / 361.35 | 620.5 / 989.6 | 531.5 / 960.6 |

Across these and the two earlier scheduler comparisons, the median within-batch difference was 0.62% faster for screenshots and 0.62% slower for DOM. Peak footprints were 37.16% and 44.74% lower, respectively. Pooling all 144 timings per platform per workload gave 362.35 versus 363.25 ms for screenshots and 364.65 versus 362.95 ms for DOM. Two of the four batches independently met both timing thresholds.

### Identical headless timing boundaries

The standard headless benchmark reads Kykeon's process completion timer. On Apple it takes shell timestamps around namespace setup, the browser and exit. To check whether this difference mattered at a 1% threshold, both guests ran the same static arm64 [exec timer](exec-timer.c) as the unprivileged user inside their existing isolation boundary. The child reads the monotonic clock immediately before sending its timestamp to the parent and executing Chromium. The parent stops the timer when `waitpid` returns. This includes the timestamp handoff, browser startup, JavaScript execution, DOM output and process exit. It excludes launching the wrapper, forking the child and setting up the Linux namespace.

Build the wrapper with `zig cc -target aarch64-linux-musl -static -O2 benchmarks/exec-timer.c -o bench-exec`. Pass the absolute path to Chromium as its first argument, followed by the usual headless calculator arguments. Both platforms sent the browser's output to the benchmark log. The harness required a successful child exit and the expected DOM output of 42.

In 24 interleaved timings per case the scheduler kernel took 370.45 ms, the previous kernel took 371.65 ms and Apple took 376.60 ms. The scheduler kernel was 1.63% faster than Apple. Over three separate peak measurements it used 523.7 MiB versus 963.1 MiB on Apple. All 81 launches passed under the prefix `matcheddom-`. These timings are reported separately from the standard headless series.

### Scheduler release build

The default build at scheduler revision `61e96c6` produced the same ELF loadable segments as the candidate in the four preceding comparisons. All six guest runtime checks passed across normal and forced block extents. The standalone guest JavaScript test returned 42 and exited successfully.

The fifth comparison tested the default build against preloaded Apple Container with balanced platform order. All 208 launches passed under the CSV prefix `schedrelease-`. The table gives medians for this batch alone.

| Workload | Kykeon / Apple time (ms) | Kykeon / Apple peak VM-process footprint (MiB) |
|---|---:|---:|
| Verified screenshot | 383.80 / 382.50 | 630.1 / 991.0 |
| Headless JavaScript | 364.05 / 360.70 | 531.3 / 960.4 |

Across all five batches, each platform contributed 192 timings and 19 separate peak-footprint measurements per workload. Both guests had one vCPU and 4 GiB of configured RAM. The [common exec-timer comparison](#identical-headless-timing-boundaries) used a different measurement interval and is reported separately.

### Shared font mapping

Two batches compared the fixed kernel at `11ef58e`, the preceding scheduler kernel, and preloaded Apple Container on one vCPU with 4 GiB of configured RAM. All three ran the same Chromium build. Each batch used every platform order four times per workload and collected three separate peak-footprint measurements per case. The second batch ran headless JavaScript first. Both kernels used the same guest archive within each workload. Each timing covers startup through the verified calculator frame or DOM result. The table gives within-batch medians.

| Batch and workload | Fixed / previous / Apple time (ms) | Fixed / previous / Apple peak footprint (MiB) |
|---|---:|---:|
| Screenshot first, screenshot | 383.10 / 395.25 / 377.00 | 619.00 / 620.80 / 990.10 |
| Screenshot first, headless DOM | 403.55 / 382.00 / 383.10 | 532.10 / 521.80 / 960.60 |
| DOM first, screenshot | 387.90 / 394.70 / 374.15 | 612.40 / 651.60 / 991.30 |
| DOM first, headless DOM | 374.70 / 377.00 / 368.60 | 530.00 / 532.00 / 960.60 |

A separate offline screenshot comparison drew “Browser text” in 24 px sans-serif and checked for nontransparent glyph pixels before drawing the calculator result. Both platforms used the same fixture and required X11 readback of the completed result. In 24 timings per platform the fixed guest and preloaded Apple took 370.90 / 289.55 ms, respectively. Four separate measurements per platform gave peak footprints of 616.05 / 992.30 MiB. This test measures local font rendering without external website traffic.

All 380 launches passed. The raw CSV prefixes are `textpaint-`, `textreverse-` and `textglyph-`. The `base` case is the previous kernel and `candidate` is the fixed kernel.

### macOS runner priority and wall-clock reads

On the M4 Pro, two modes of the same Solo5 runner executed the shipping guest at `50170c4`. One mode requested `QOS_CLASS_USER_INTERACTIVE` on the thread that creates and runs the vCPU, before VM creation. The other inherited its usual scheduling policy. The first batch used each ordering of the three platforms once per workload for timing, followed by three separate lifetime peak measurements per platform. The repeat used each ordering three times, starting in reverse order. Each run used one vCPU and 4 GiB, with the offline DOM or digit-readback check. All 108 launches passed.

| Median | Default Solo5 | Interactive Solo5 | Preloaded Apple |
|---|---:|---:|---:|
| Headless (ms) | 363.85 | 362.40 | 317.20 |
| Headful (ms) | 427.95 | 381.50 | 314.10 |
| Headful repeat (ms) | 355.50 | 388.35 | 313.70 |
| Headless peak (MiB) | 568.4 | 567.9 | 961.5 |
| Headful peak (MiB) | 658.9 | 649.8 | 991.3 |

The headful difference reversed on repetition. The shipping runner retains its default priority. [Individual startup trials](host-qos-startup.csv)

A separate instrumented runner counted hypercalls and timed their handlers over five full VM lifetimes per workload. Median wall-clock reads numbered 2,266 headless and 2,426 headful. In three more VMs per platform, a static arm64 probe issued 32,768 direct syscalls per clock. Median Solo5 monotonic, realtime and gettimeofday costs were 883, 1,620 and 1,657 ns per call. Linux in Apple Container took 138, 138 and 128 ns. Multiplying the measured per-call difference by the browser count puts the wall-clock syscall gap on the order of 3–4 ms, subject to differences between the probe and the browser. Host poll handlers accumulated about 14 ms per VM including time waiting for events. [Hypercall counts](host-hypercall-counts.csv), [clock probe](host-clock-cost.c) and [per-VM timings](host-clock-cost.csv).

### Headless startup by workload on the readiness release

Both platforms launched the same arm64 Chromium under the static exec timer with one vCPU and 4 GiB in each new VM. The timer starts immediately before Chromium exec and stops after the child exits. Each workload had eight timing trials and two separate macOS VM-process peak measurements per platform. The Apple guest read the browser and libraries into cache before timing. The release Solo5 guest used its read-only archive. Each invocation checked its expected output and exit status.

| Workload | Solo5 (ms) | Preloaded Apple (ms) | Solo5 / Apple peak (MiB) |
|---|---:|---:|---:|
| Print version | 25.80 | 10.30 | 153.0 / 838.1 |
| Dump empty DOM from about:blank | 356.45 | 309.55 | 569.9 / 962.9 |
| Render JavaScript calculator and dump DOM | 365.25 | 312.10 | 570.0 / 963.3 |
| Same calculator with first-run and default-browser checks suppressed | 365.75 | 312.70 | 571.0 / 964.5 |

The empty page already showed 46.90 ms of the 53.15 ms calculator gap. Printing the version alone showed a 15.50 ms gap. These are differences between independent workload medians. They include Chromium shutdown and do not time individual browser phases. Adding `--no-first-run --no-default-browser-check` did not reduce median startup on either platform. All 80 launches passed, including the first Solo5 version and first-run-check trials at 199 and 976 ms respectively. [Per-launch data](headless-startup-workloads.csv)

### Single glibc malloc arena on the readiness release

A fresh-VM recheck applied `GLIBC_TUNABLES=glibc.malloc.arena_max=1` to both platforms. All 64 launches passed the usual headless DOM or headful digit check. For each cell, six trials measured startup and two separate trials measured peak host VM footprint. Both guests had one vCPU and 4 GiB. Apple preloaded the browser and libraries, and the headful case also preloaded Xvfb and keyboard data.

| Workload | Default Solo5 (ms / MiB) | Single arena Solo5 | Default Apple | Single arena Apple |
|---|---:|---:|---:|---:|
| Headless JavaScript | 364.60 / 568.2 | 366.60 / 568.6 | 318.70 / 962.2 | 276.75 / 961.9 |
| Verified screenshot | 353.95 / 634.7 | 412.90 / 649.7 | 321.75 / 991.4 | 314.70 / 991.6 |

The single-arena configuration failed to improve either Solo5 workload. Headful timings varied widely, and the two peak samples per cell provide only a coarse footprint comparison. [Individual arena trials](readiness-malloc-arena.csv)

### Time to observe the empty DOM and time to exit

The shipping readiness kernel and preloaded Apple Container ran an identical static pipe observer. It timestamps the child immediately before exec, the first parent read containing the expected DOM marker, and the return from waiting for the primary browser to exit. The blank fixture required the complete empty HTML document. The calculator required its result element containing 42. Observing output includes any delay in scheduling the reader. It measures headless DOM delivery, which can occur at a different time from a visible frame.

| Page and raster setting | Solo5 to output / output to exit (ms) | Apple to output / output to exit (ms) | Solo5 / Apple total (ms) |
|---|---:|---:|---:|
| Blank, default | 342.39 / 15.68 | 267.13 / 38.08 | 358.09 / 307.26 |
| Calculator, default | 347.18 / 16.33 | 274.76 / 37.23 | 362.99 / 316.58 |
| Blank, one raster thread | 340.06 / 16.31 | 266.67 / 40.22 | 355.92 / 308.82 |
| Calculator, one raster thread | 351.20 / 16.35 | 275.95 / 34.85 | 367.55 / 313.40 |

Each interval is a separate median of eight timings. Two additional trials per case measured lifetime peak footprint. Both platforms had one vCPU, 4 GiB, a fresh VM and a fresh profile. The default blank page appeared 75.26 ms later on Solo5, while the remaining shutdown interval was 22.40 ms shorter. Explicitly setting `--num-raster-threads=1` did not consistently reduce startup. All 80 launches passed. [Pipe observer](dom-exit-timer.c) and [individual intervals and footprints](readiness-dom-output.csv).
