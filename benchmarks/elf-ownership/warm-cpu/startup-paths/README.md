# Executable startup and pathname costs

Three independent running VMs per platform each executed 16 new Chromium processes per workload. A static parent verified the library listing, version string or calculated DOM and the child's exit status. Each VM had one vCPU and 4 GiB. The Kykeon ownership kernel used best-fit placement, shared lookup and lifetime tracking, heap-growth collection, low-memory and private-frame discard at their default experimental cadences, indexed wait and timer sweeping. All workloads used the same arm64 Chromium executable.

| Workload | Kykeon / Apple warm time | Kykeon / Apple instructions | Kykeon / Apple peak footprint |
|---|---:|---:|---:|
| List dynamic dependencies | 8.71 / 4.18 ms | 66.9 / 9.6 million | 155.8 / 257.1 MiB |
| Print Chromium version | 11.45 / 13.29 ms | 101.4 / 69.4 million | 156.5 / 325.1 MiB |
| Render the JavaScript calculator | 331.96 / 204.05 ms | 3,643 / 1,775 million | 787.9 / 704.8 MiB |

Warm figures are medians over launches 2–16 within each VM, then across three VMs. Instructions are for the macOS VM process on each platform. Peak is its lifetime physical footprint as observed through launch 16. Dependency listing used the dynamic linker's trace mode. Version invoked Chromium with its version option. Calculator launches created fresh profiles and disabled shader disk caching. These are three independent workloads. Subtracting their times cannot isolate an individual browser phase. Local compilation overlapped some trials. [Per-launch observations](stages.csv)
