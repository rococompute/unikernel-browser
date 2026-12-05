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

## Child reparenting during exit

On exit, Kykeon visits the process table to find children of the exiting process. The experimental Soma change captures the exiting process's PID once, reads the current parent of each visited process and fetches the current init PID only for a match. It still visits every process. Two added checked properties cover unrelated entries and the ordering of the init lookup and parent update. [Soma policy and properties](adopt.patch)

A 64-launch comparison measured the candidate at 359.8 ms and 981.7 MiB, stock at 365.0 ms and 984.1 MiB, and Apple at 210.5 ms and 782.1 MiB. Regenerating the original lifecycle module with the installed Soma compiler changed how existing binds were lowered, so a second series built both policies with that compiler. In its two paired VMs the candidate took 352.2 and 368.0 ms, versus 345.7 and 355.6 ms for the regenerated control. Peak footprint changed by +2.6 and −18.2 MiB respectively. The favorable stock comparison did not hold against the matched control. [Stock and Apple comparison](sustained.csv) and [matched extraction comparison](matched.csv)

A separate 16-round process test passed on stock Kykeon, the candidate and Apple. Each round checked that an unrelated child kept its parent, an orphan observed its new parent, the adopter collected exit status 42 exactly once, and a final wait returned ECHILD. [Process test](adoption.c)

Guest-clock instrumentation timed the entire child-reparenting traversal, including its callbacks. With an empty worker the median total per warm launch fell from 0.079 ms to 0.040 ms. With 128 retained children it fell from 0.225 ms to 0.106 ms. Each estimate covers 30 launches across two VMs. The original traversal accounts for about 0.15 ms of the 6.5 ms startup increase under process-table pressure. Separate instrumentation recorded no full-table wait4 scans in these warm launches. Shared-backing sweeps averaged 0.504 ms with the empty worker and 0.466 ms with retained children. For sweeps the entries field records table size at invocation. [Per-launch timings in nanoseconds](scan-times.csv)

Four additional sampled VMs produced roughly 6,900 warm program-counter samples each. About 41% in either setup fell outside resolved kernel symbols. The largest resolved groups included function application, memory copying and clearing, and snapshot handling. This sample does not localize the remaining pressure cost to a single function. [Per-VM sample counts](pc-samples.csv)
