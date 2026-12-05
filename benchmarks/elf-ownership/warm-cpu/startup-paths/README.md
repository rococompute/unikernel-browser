# Executable startup and pathname costs

Three independent running VMs per platform each executed 16 new Chromium processes per workload. A static parent verified the library listing, version string or calculated DOM and the child's exit status. Each VM had one vCPU and 4 GiB. The Kykeon ownership kernel used best-fit placement, shared lookup and lifetime tracking, heap-growth collection, low-memory and private-frame discard at their default experimental cadences, indexed wait and timer sweeping. All workloads used the same arm64 Chromium executable.

| Workload | Kykeon / Apple warm time | Kykeon / Apple instructions | Kykeon / Apple peak footprint |
|---|---:|---:|---:|
| List dynamic dependencies | 8.71 / 4.18 ms | 66.9 / 9.6 million | 155.8 / 257.1 MiB |
| Print Chromium version | 11.45 / 13.29 ms | 101.4 / 69.4 million | 156.5 / 325.1 MiB |
| Render the JavaScript calculator | 331.96 / 204.05 ms | 3,643 / 1,775 million | 787.9 / 704.8 MiB |

Warm figures are medians over launches 2–16 within each VM, then across three VMs. Instructions are for the macOS VM process on each platform. Peak is its lifetime physical footprint as observed through launch 16. Dependency listing used the dynamic linker's trace mode. Version invoked Chromium with its version option. Calculator launches created fresh profiles and disabled shader disk caching. These are three independent workloads. Subtracting their times cannot isolate an individual browser phase. Local compilation overlapped some trials. [Per-launch observations](stages.csv)

## Repeated pathname parsing

Two independent prototypes changed only lexical pathname operations in generated Kykeon code. Neither cached filesystem lookup, symlink resolution or permissions. Each guest had three modes selected by one data word. Mode 0 ran the original logic. Mode 1 enabled the candidate. Mode 2 also checked each fast result against the original logic. Before timing, mode 2 completed all 16 launches for each of dependency listing, version and calculator. Timings below used three VMs per case with 16 launches each.

* A 256-slot direct-mapped cache reused the immutable result of splitting the same string on slash. Keys longer than 256 bytes bypassed it. Through calculator launch 16, the checked VM saw 153,321 hits and 15,109 misses, including work during startup. Median warm time was 339.9 ms versus 341.6 ms with the cache disabled. Instruction counts were 3.655 and 3.656 billion. Apple timing in this batch varied from 203.9 to 322.5 ms across the three VM medians. [Split cache prototype](split-cache.patch) and [measurements](split-cache.csv)
* A scan returned the original string when it was already a canonical absolute path and the caller supplied the native lexical operations. Relative paths and paths with empty, dot or parent components used the existing normalizer. Root was handled directly. The checked kernel confirmed equality on 114,710 fast calls through calculator launch 16 and used the fallback 4,675 times. A separate host differential check enumerated 488,281 inputs of length 0–8 over five bytes, including slash, dot, NUL and 255. Median warm calculator startup was 333.4 ms versus 334.1 ms on its control, at 3.633 versus 3.653 billion instructions. Apple took 203.9 ms. [Canonical scan prototype](canonical.patch) and [measurements](canonical.csv)

The prototype patches target the generated files in the staged Kykeon tree, before the ownership guest is built. Their three-word C setting contains the mode in its middle word. In the CSV files the candidate is labeled cached in both series. The canonical scan retains no path cache.

Over 64 fresh retained profiles in each of two VMs per configuration, the canonical scan took 350.3 ms and peaked at 992.3 MiB versus 353.0 ms and 977.5 MiB on its matched control. Apple took 203.4 ms and peaked at 782.5 MiB. The scan saved about 28 million instructions per warm launch but increased peak footprint in both pairs. Both pathname changes remain benchmark prototypes. [Sustained comparison](canonical-sustained.csv)

## Sampling indirect function calls

An interrupting tender sampled the guest PC and link register at approximately 500 µs intervals. Three more VMs ran 16 calculators each on the original ownership image. Launches 2–16 contributed 20,614 samples, excluding the driver's explicit rest periods. Of those, 734 (3.56%) landed inside OCaml's two-argument application helper. The disassembled helper checks the closure arity. A matching closure takes a direct branch. Otherwise the helper applies the arguments in two stages. The two-stage branch contained 416 samples, the direct branch 61, and the shared entry 257. These are samples of execution time within the helper, so their proportions do not estimate the frequency of each type of call.

For 339 of the 734 samples the link register pointed back into the helper itself. Among identifiable sites, 73 pointed into the Soma effect runtime's run_invoke, 93 into two advance workers, and 24 into loop. The link register identifies a return address, which can differ from the original caller after a nested call or tail call. [Link-register sites by VM](apply-samples.csv) and [sampled instruction offsets](apply2-offsets.csv)
