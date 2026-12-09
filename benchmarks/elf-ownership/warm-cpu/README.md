# Warm Chromium startup under host hardware counters

Three independent one-vCPU, 4 GiB VMs per platform ran eight launches each. The driver idled for 150 ms, ran a 300-million-instruction integer loop, then started headless Chromium with a fresh profile and verified the JavaScript DOM result and exit status. Files warmed naturally after the first launch. Each observation below is the median over launches 2–8 across three VMs. The host sampled the Solo5 tender or Apple Virtualization VM process at the driver's markers.

| Per warm launch | Apple Container | Kykeon |
|---|---:|---:|
| Guest elapsed time | 207.1 ms | 325.6 ms |
| Host process CPU time | 200.6 ms | 325.6 ms |
| Retired instructions | 1.754 billion | 3.767 billion |
| Cycles | 821 million | 1,424 million |
| Host process disk bytes read | 126,976 | 0 |

The calibration loop retired 300.2 million instructions on each platform. The VM counters include guest and helper activity. Guest-only Linux hardware counters were unavailable on this host. Host footprint is the process lifetime peak so far. [Driver](browser-cpu.c) and [phase measurements](vm-usage.csv).

A separate instrumented Solo5 guest read the host counters around guest user execution. An interval ending at the next user entry includes guest scheduling and may end in a different task. Full instrumentation attributed approximately 1.22 billion instructions to user execution and 2.59 billion to intervals between user entries, over roughly 52,500 transitions per warm launch. Two VMs ran at each of three sampling rates. The 1-in-8 and 1-in-64 estimates also placed most instructions between user entries. Sparse sampling can miss a single long interval. To estimate instructions, subtract the per-read calibration multiplied by the sample count, then multiply by the inverse sampling rate. The recorded cycle columns are raw. [Execution intervals](execution-split.csv), [guest changes](guest-counters.patch), [tender changes](tender-counters.patch) and [marker driver](split-driver.c).

The largest median instruction totals following individual transitions were 437 million for epoll_pwait, 281 million for mmap, 245 million for data aborts, 238 million for clone and 208 million for munmap. These totals include the work leading up to resumption. For example, about 235 million instructions followed positive-timeout epoll calls that resumed a different task. Groups below 512 use arm64 Linux syscall numbers. Groups 513–516 denote data abort, instruction abort, other syscall and other exception. [Per-launch groups](call-groups.csv) and [overall accounting](group-overhead.csv).

In the [interval detail measurements](interval-details.csv), epoll shapes 0–2 denote zero, infinite and positive timeout. Shapes 10–13, 20–23 and 30–33 denote mmap, munmap and mprotect grouped by length (up to 4 KiB, 64 KiB, 1 MiB and larger). Shapes 40–41 denote clone with and without CLONE_VM. Detailed fault shapes use 100 + 128 × address region + 64 × write bit + ARM fault status. Region 3 starts at frame_end. Next-context code 4 indicates a task switch. Codes 0, 1 and 2 indicate the same context with register x0 zero, negative or positive. Only syscall returns give x0 a result interpretation.

Three additional Apple VMs read the container's cgroup v2 cpu.stat at each phase boundary. Warm Chromium launch medians were 188 ms total accounted CPU, 132 ms user and 60 ms system. Each median was calculated independently. The calibration loop used 48 ms user and zero measured system time, and the idle phase had zero median accounted CPU. Values observed on this guest advanced in 4 ms increments. These counters cover container tasks, while the Darwin counters above include VM helper activity. [Instrumentation](apple-cgroup.patch) and [per-phase deltas](apple-cgroup.csv).

The [child-start measurements](child-start/README.md) break synchronous clone time down by action and test the first scheduling turn of a new child.

A [cross-platform syscall census](syscall-census/README.md) measures which syscall returns are more frequent in each guest during a verified warm launch.
