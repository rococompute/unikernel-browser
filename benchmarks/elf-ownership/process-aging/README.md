# Startup as the guest process table grows

In four stock ownership VMs from the preceding 64-launch experiments, median calculator startup increased from 342–347 ms over launches 2–9 to 355–365 ms over launches 57–64 (rounded). The corresponding VM-process instruction count increased by 266–309 million per launch. Apple's four VMs went from 225–228 ms to 200–204 ms, with much smaller changes in executed instructions. These comparisons involve retained browser profiles, allocator state and file caches as well as process-table growth. [Per-VM windows](age-windows.csv)

## Isolating exited processes

A static supervisor creates a worker, waits for it to finish the test setup, then replaces itself with the original calculator driver. The worker either starts no children, starts and waits for 128 children, or starts 128 children and leaves them waitable. Each setup child exits immediately. The worker waits for the child's pipe writer to close before starting the next child. In all three cases the worker stays alive while the calculator runs. It is a sibling of the browser processes. Init still waits for each Chromium process by PID, so this setup adds no successful init waits or additional discard passes before the first launch.

Each configuration ran in two fresh VMs in opposite orders. Each VM had one vCPU and 4 GiB and launched 16 fresh profiles. Startup is the median of the two VM medians over launches 2–16. The peak host VM footprint includes setup. All 192 browser runs computed 42 and exited successfully.

| Platform and setup | Warm startup | VM instructions per warm launch | Peak host footprint |
|---|---:|---:|---:|
| Kykeon, empty worker | 326.7 ms | 3.650 billion | 801.4 MiB |
| Kykeon, children reaped | 326.7 ms | 3.640 billion | 810.8 MiB |
| Kykeon, children retained | 333.2 ms | 3.704 billion | 795.0 MiB |
| Apple, empty worker | 202.3 ms | 1.768 billion | 706.8 MiB |
| Apple, children reaped | 203.7 ms | 1.766 billion | 706.9 MiB |
| Apple, children retained | 200.4 ms | 1.758 billion | 707.8 MiB |

Relative to waiting for the same 128 children, leaving them in the table increased Kykeon startup by 6.5 ms and instruction count by about 65 million. This experiment measures the incremental cost of the retained entries across all kernel paths. [Supervisor](supervisor.c) and [per-launch results](pressure.csv)
