# Returning from a browser system call

The browser scheduler normally dispatches a trace check, then a register read when it needs to compare the current program counter against the saved value. The first Soma change consumes an immediately following register read in the same scheduler step. The second also consumes an immediately following register write. Each invokes the same register callbacks with the action's original arguments. Other actions resume through the existing interpreter. Both source variants verified and extracted. The benchmark kernels used the generated trace branch, matched 1,280-trap first child turns, and matching 4 KiB-aligned distribution library segments. [Read change](trace-read.patch) and [read and write change](trace-read-write.patch)

In two instrumented VMs, the read path ran a median 33,650 and 33,731 times during warm launches 2–16. Both guests checked the DOM and Chromium exit on every launch. The counter was disabled outside the launch boundaries. [In-browser counts](observed-reads.csv)

Four fresh VMs per configuration checked 32,768 results per syscall. Each verified a blocking pipe read across fork, the byte transferred and the child's exit. Separate traced Kykeon runs checked the successful calls and the expected EBADF error. Both candidate kernels passed the runtime, wait and static and PIE exec tests. [Probe](syscalls.c), [direct read-path comparison](read-syscalls.csv) and [direct read/write comparison](write-syscalls.csv)

| Direct syscall | Control / read / Apple (ns) | Control / read and write / Apple (ns) |
|---|---:|---:|
| getpid | 839.3 / 828.0 / 127.5 | 800.9 / 798.0 / 118.3 |
| getuid | 689.7 / 672.2 / 129.9 | 661.4 / 653.9 / 120.1 |
| close with invalid descriptor | 848.3 / 838.9 / 134.0 | 812.3 / 813.1 / 122.6 |

Each initial fresh comparison ran all six platform orders twice for browser timing and once separately for host VM peak memory. The read variant reached the verified frame in 388.6 ms versus 497.3 ms on control, with peak footprints of 626.1 versus 619.2 MiB. The read/write variant took 397.1 ms versus 346.8 ms on its control, with peaks of 604.2 versus 626.3 MiB. On the headless DOM both changes were within 6 ms of their controls. The 16-launch comparisons retained a new browser profile per launch. The read variant reduced peak in all three VMs with mixed elapsed times. The read/write variant reduced mean warm time in all three VMs with mixed peak memory. [Read fresh](read-fresh.csv), [read repeated](read-repeated.csv), [read/write fresh](write-fresh.csv) and [read/write repeated](write-repeated.csv)

In a separate four-way comparison, each workload ran 16 timing and eight footprint rounds with all 24 orders represented in aggregate. The read variant reached the frame sooner than control in nine of 16 pairs, with a median paired advantage of 23.9 ms. Across headless timing pairs the median advantage was 0.8 ms. The median read/write advantage was 7.7 ms for the frame and 1.8 ms headless. All 192 launches verified the DOM or visible digits. [All four configurations](holdout.csv)

| Variant | Verified frame (ms) | DOM (ms) | Frame peak (MiB) | DOM peak (MiB) |
|---|---:|---:|---:|---:|
| Control | 390.3 | 355.6 | 632.8 | 550.8 |
| Read | 352.1 | 354.8 | 608.8 | 549.9 |
| Read and write | 426.3 | 355.2 | 611.8 | 546.8 |
| Preloaded Apple | 321.4 | 322.2 | 990.2 | 961.5 |

## Sustained startup

Two fresh VMs per configuration each completed 64 launches and verified every DOM result and browser exit. Means use launches 2–64 within each VM. Peak is the host VM process lifetime peak at launch 64. [All 512 launches](sustained.csv)

| Variant | Warm time by VM (ms) | Instructions by VM (billions) | Final peak by VM (MiB) |
|---|---:|---:|---:|
| Control | 366.4 / 369.6 | 3.860 / 3.858 | 925.2 / 896.8 |
| Read | 369.8 / 368.8 | 3.849 / 3.851 | 937.5 / 918.6 |
| Read and write | 368.3 / 369.1 | 3.842 / 3.840 | 902.0 / 927.9 |
| Apple | 208.8 / 208.2 | 1.767 / 1.766 | 781.8 / 781.5 |

Both changes reduced retired instructions in both Kykeon pairs. Each had mixed elapsed-time results. The read-only change increased peak in both VMs, and the read/write change had mixed peak results.

## Same executable layout

A read-only switch enabled the saved-register read optimization in an otherwise identical executable. The on and off images differed by one byte in each build. Twelve fresh timing rounds and six fresh footprint rounds per workload compared both switch settings with Apple. [Fresh samples](switch-fresh.csv)

The earlier first-frame gain reversed. With the switch on, median first-frame time rose from 363.0 to 466.2 ms. The median paired increase was 88.7 ms, with four faster rounds out of twelve. Median peak rose from 609.2 to 625.8 MiB. Headless DOM time improved by 3.0 ms in the median pair, with nine faster rounds out of twelve. Median DOM peak rounded to 550.5 MiB for both settings.

Three more VMs per configuration each ran 16 DOM launches. Kykeon's warm means ranged from 355.1 to 359.1 ms with the switch off and 353.8 to 360.2 ms with it on. Apple ranged from 215.7 to 216.6 ms. The change showed no repeatable benefit across workloads. [Repeated samples](switch-repeated.csv)
