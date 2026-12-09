# ELF image lifetime experiment

The browser release allocates one contiguous interval for each position-independent executable and interpreter. Its process mapping list contains individual load segments. On exit the allocator recovers those segments and keeps the padding between them reserved. A second problem occurs when the same PID calls exec again. Kykeon clears the old mapping list before installing the replacement image.

This candidate records the exact ET_DYN allocations in the Lwt scope of each load. It subtracts the returned image mappings from each reservation and keeps the remaining padding separately for cleanup. The file mapping list stays segment-based. Each fork holds a reference to the previous image until the borrowing process replaces its image or exits. Image replacement keeps the old address-space state until commit. Failure releases the attempted allocations and restores the old memory fields.

The lifetime and interval policy is in [image_lifetime.soma](image_lifetime.soma). Its checked examples cover retirement order, borrowing and interval subtraction. The experimental adapter in [staged-kernel.patch](staged-kernel.patch) attaches it to the generated runtime. Integration into the Kykeon source build and validation of concurrent exec calls in a multithreaded process remain open.

## Reproduce

After building the standard browser kernel, run these commands from the unikernel-browser repository.

```sh
python3 benchmarks/elf-ownership/build-experiment.py
python3 benchmarks/elf-ownership/check-failed-exec.py _build/elf-ownership/agent.hvt
```

The first command extracts the checked policy, builds under the existing Kykeon build lock, and restores the staged source files. The second runs a fork control and then a failed exec in the child. Both processes check their private bytes. The experimental kernel passed both. Running this check against the recorded release produces exit 4 on the failed-exec case. The child faults on return to user code.

The [reuse probe](reuse.c) builds with `zig cc -target aarch64-linux-musl -static -fPIE -pie -O2`. Give it `exec 1` for 64 replacements in a single PID or `spawn 1` for 64 successive children. Its 48 MiB BSS makes leaked address ranges observable in a short test.

## Results

The cleaned-up reuse fixture stopped at image 40 in same-PID mode and after 46 completed children on the release. Both reached 64 on the candidate. In a separate test, immediately releasing the parent's old maps changed bytes still visible to its child. Retaining the previous image allowed the parent to exec and the child to read its original bytes. An additional diagnostic injected a stack-setup failure after loading each replacement. The final candidate reached the injected failure on all 64 attempts and continued executing the original image. [Guest check results](guest-checks.csv).

Each browser VM ran 16 calculator launches with new profiles and verified the result and exit status after each one. The final batch ran each of the six platform orders once. Sixteenth-launch medians were 414.88 ms on the candidate, 408.64 ms on the full-reservation control and 217.74 ms on fresh Apple Container. The corresponding lifetime peak physical footprints were 1,088.27, 1,085.07 and 720.66 MiB. The `detached` batch identifies the final candidate. Earlier batches record the intermediate experiments. [Individual launches](browser-runs.csv).


A separate single-launch batch measured twelve timings and three peak footprints per case. Headless JavaScript took 414.60 ms on the candidate, 409.75 ms on the release and 356.35 ms on preloaded Apple. Their respective peaks were 572.3, 572.0 and 963.0 MiB. The verified screenshot took 388.55, 387.00 and 363.30 ms, with peaks of 602.9, 637.4 and 990.5 MiB. All 90 trials passed. [Individual fresh-VM trials](single-launch.csv).

In six additional VMs, instrumentation timed synchronous syscall dispatch during the entire fourth calculator launch, including Chromium's child processes. The three largest median totals were 49.62 ms in 114 clone calls, 25.26 ms in roughly 1,663 memory mappings and 16.02 ms in 4,523 epoll waits. Timing stops when the dispatcher returns a promise, so a pending operation's subsequent wait falls outside this measurement. These are instrumented guest times. [Syscall counts and synchronous dispatch times](dispatch.csv).

A second six-VM series grouped clone calls by their Linux flags. The 12 calls that created processes with separate address spaces consumed 37.55 ms per launch. The three process clones sharing an address space took 4.49 ms. Thread creation took 5.54 ms across a median 98.5 calls. This identifies private process creation as the largest measured part of clone dispatch. [Per-flag timings](clone-flags.csv).

On a fourth calculator launch, native instrumentation inside clones with separate address spaces measured a median 14.55 ms in snapshot range traversal, 1.61 ms inheriting deferred executable segments, and 3.04 ms clearing memory. Address-space creation itself took 0.095 ms. The single-page snapshot helper ran a median 113,617 times and took 8.39 ms including instrumentation overhead. Range traversal calls that helper, so their inclusive times overlap. Each median covers six VMs using the experimental ownership kernel. [Native call counts and inclusive times](clone-native.csv).

#### Snapshot batching and private file backing

During private clones on the fourth launch, the single-page helper inherited a median 35,616 file leaves, found 26,464 matching immutable parent frames and sampled 51,370 frames across six VMs. The helper returned zero backing for 37,912 leaves. A sampled frame can also count toward one of the backing totals. [Guest counters](snapshot-paths.csv).

Each comparison below used all six platform orders. Every VM launched 16 separate calculator processes with fresh profiles, checked the DOM result and required successful process exit. Footprint is the VM process’s lifetime peak on macOS.

| Experiment | Launch 16, control / candidate / fresh Apple (ms) | Peak, control / candidate / fresh Apple (MiB) |
|---|---:|---:|
| Batch consecutive inherited file leaves during range traversal | 396.38 / 392.84 / 210.58 | 1,087.16 / 1,086.83 / 720.74 |
| Back aligned archive reads with private host file mappings | 401.10 / 489.79 / 210.08 | 1,084.15 / 2,247.18 / 720.49 |

The batching experiment reused the existing leaf-copy routine when the child already had a low-slot array. Its observed median gain was under 1%. The private-backing experiment combined the ownership kernel with the guest read helper and HVF runner from commit `2636dce`. Both Solo5 variants in that batch used the same 16 KiB-aligned archive. The candidate’s peak more than doubled across 16 launches. Its single-launch memory savings do not carry over to this workload. [Individual launches and lifetime peaks](browser-runs.csv).

#### Choosing a smaller free range

The [best-fit Soma allocator experiment](best-fit.patch) chooses the shortest contiguous free run satisfying the requested size and alignment. It allocates at the same aligned upper edge within the run and breaks ties toward the higher address. The allocator’s existing checks for reservations, zeroing and coalescing still apply. Three checked examples cover preserving a larger run, rejecting a smaller run that fails alignment, and ties.

Build the variant with `python3 benchmarks/elf-ownership/build-experiment.py --best-fit`. Its output is `_build/elf-ownership/best-fit.hvt`. The build command reproduced the timed kernel byte for byte. Its SHA-256 was `ef0151a99bde2adcd9371923cf67b7859c14b747c651621059e19e68dca0ae4f`. The fork control and failed-exec rollback probe both passed. The variant completed 64 replacements in one process and 64 separate child processes. The runtime and executable checks passed in direct and forced-extent modes, along with all eight browser compatibility cases.

| 16 launches per VM | Launch 16 (ms) | Lifetime peak (MiB) |
|---|---:|---:|
| Ownership kernel, original allocator | 405.81 | 1,086.45 |
| Ownership kernel, best fit | 409.93 | 938.75 |
| Fresh Apple Container | 213.49 | 720.55 |

Best fit reduced peak footprint by 13.6% across six VMs per platform. In a separate six-VM batch the same best-fit kernel with [host zero-page replacement](../host-zero-remap.patch) peaked at 902.05 MiB in 417.04 ms. With its usual runner it peaked at 938.42 MiB in 400.87 ms. Apple peaked at 720.92 MiB in 209.90 ms. [Individual launches and peaks](browser-runs.csv).

Eight more best-fit VMs sampled the guest program counter from the third calculator’s completion through the fourth calculator’s completion. Of 3,901 samples, 2,375 resolved to kernel symbols. The OCaml two-argument application routine accounted for 170, the native copy wrapper for 117, guest memory fill for 80, snapshot range traversal for 63, and the allocator’s free-range merge function for 42. These are sample counts from an interrupting host runner. [Per-VM counts](fourth-launch-samples.csv).

A fresh-VM comparison found a headful regression. Best fit took 574.35 ms to the verified Xvfb frame, versus 373.05 ms with the original allocator and 355.40 ms on preloaded Apple. Peak footprints were 642.4, 599.0 and 990.8 MiB. Headless JavaScript took 406.45, 409.90 and 356.65 ms, with respective peaks of 572.7, 571.1 and 962.8 MiB. Each case used twelve timings and three separate footprint trials. [Single-launch results](best-fit-single-launch.csv).

The fourth-launch profile prompted two further experiments. Fusing the allocator’s insertion and coalescing passes produced exactly the original free list under a checked proof for arbitrary input lists. In six VMs per platform, launch 16 took 412.00 ms with the fused pass, 404.47 ms with ordinary best fit, and 215.96 ms on Apple. Peak footprints were 940.25, 938.43 and 720.65 MiB. A separate experiment split two-argument applications in Soma’s effect worker into a callback and an opaque thunk application. Launch four took 363.52 ms, versus 372.20 ms with ordinary best fit and 227.66 ms on Apple. Its peak increased from 684.46 to 686.40 MiB. [Fourth-launch callback results](callback-dispatch.csv).

#### Timing the verified headful frame

The calculator encoded its navigation time origin, response start and script timestamp as grayscale pixels below the digits. An X11 client required both the digit pattern and the timing markers in the same screenshot. The guest recorded wall time at launch and readback, and independently measured elapsed monotonic time. All 36 runs passed. The instrumented page added twelve small rectangles to the canvas.

| Median of 12 VMs (ms) | Launch to navigation | Navigation to response | Response to script | Script to verified frame | Total |
|---|---:|---:|---:|---:|---:|
| Ownership kernel, original allocator | 211.1 | 2.8 | 126.4 | 37.2 | 379.2 |
| Ownership kernel, best fit | 207.6 | 2.8 | 133.9 | 40.1 | 411.1 |
| Preloaded Apple | 133.8 | 4.4 | 77.7 | 56.5 | 271.4 |

Each column is a separate median. Three best-fit trials exceeded 500 ms. Their median response-to-script interval was 321.5 ms, versus 130.7 ms in the other nine. Individual slow frames also had delays before navigation or after script execution. The measurements narrow the headful gap to particular intervals without identifying a single event responsible for all slow frames. [Per-frame timings](verified-frame-stages.csv).

Splitting the placement policy at 2 MiB localized the memory benefit. Applying best fit only below 2 MiB reduced the 16-launch peak from 1,087.16 to 945.25 MiB. Launch 16 took 405.80 ms versus 404.46 ms on the control. Applying it only at or above 2 MiB increased the peak from 1,084.72 to 1,182.19 MiB, with launch times of 405.59 and 406.20 ms. In separate fresh-VM screenshot trials, small-only best fit took 520.35 ms versus 379.50 ms for its control. Large-only best fit took 399.35 ms versus 389.00 ms for its control. [Repeated launches](browser-runs.csv) and [screenshot time and memory](allocator-size-screen.csv).

#### Shared-file mappings across browser launches

Across three best-fit VMs, the guest’s shared-file registry grew by 96.03, 95.72 and 94.25 MiB between launches 4 and 16. The guest’s free low memory fell by exactly the same byte counts in the corresponding VMs. At exit 16 the registry contained 1,585–1,587 files. This accounts for the low allocator’s net loss over those twelve launches. Host peak physical footprint also includes other guest memory. [Registry, process and allocator counts](shared-registry.csv).

The [isolated shared-file probe](shared-file-lifetime.c) made sixteen 2 MiB mappings without Chromium. With separate memfds and shared mappings the registry held 32 MiB after the last close and unmap. Reopening the mapping on one retained descriptor held 2 MiB and preserved the previous write. Private mappings of separate files left the full initial free space available. All three VM repetitions had the same byte counts. To run the functional controls, build with `zig cc -target aarch64-linux-musl -static -O2 shared-file-lifetime.c -o probe` and run `probe unique`, `probe reuse`, and `probe private` in the guest. The optional `report` argument invokes the experimental diagnostic syscall after each cycle. [Individual checks](shared-file-lifetime.csv).

A separate diagnostic recorded weak references to mapped file nodes, then collected the managed heap at idle checkpoints. After launch 16, 98–103 MiB of backing belonged to expired file nodes for which a process had received a direct address. All three VMs also had a live high-address view of one expired inode. Dropping entries solely because the file object disappeared would endanger an inherited or still-mapped buffer. [Reachability measurements](shared-reachability.csv).

#### Looking up shared pages on unmap

The standard low-address unmap provider flattens the registry into a list, then checks whether the first page of the requested range belongs to any backing. The [Soma lookup](shared_witness.soma) searches the inode buckets for a single matching range and passes that witness to the existing unmap planner. Its [checked property](shared_witness.exp) proves equivalence of the per-bucket membership result to searching all entries. The checked experiment can be built with `python3 benchmarks/elf-ownership/build-experiment.py --best-fit --shared-lookup`.

In the six-VM comparison, launch 16 fell from 379.20 to 360.82 ms. Peak footprint was 933.20 MiB on the control and 936.88 MiB on the lookup variant. Fresh Apple took 204.10 ms and peaked at 720.66 MiB. The earlier native short-circuit prototype took 367.08 ms versus 382.49 ms for its own control. Neither variant removes backing entries. [Individual launches and peaks](browser-runs.csv).

#### Backing lifetime prototype

The optional `--shared-lifetime` switch adds an experimental OCaml adapter to the ownership kernel. It tracks shared file mappings, keeps a conservative per-process hold on each inode until process exit, copies the holds at fork, and shares them among processes that share a VM. Collection checks the weak file-node reference, the surviving process holds and the registered live views and ranges. The combined build also protects live process maps and heaps. It runs collection after an ordinary successful wait when another 64 file entries have accumulated. The separate test syscall forces a major collection and reports the released bytes. Run the guest checks with `python3 benchmarks/elf-ownership/check-shared-files.py --check-reclaim _build/elf-ownership/best-fit-shared-lookup-shared-lifetime.hvt`.

In the isolated probe, 16 exited children each left a 2 MiB mapping. The combined build recovered all 32 MiB at the checkpoints. With a single still-live process creating and unmapping the same number of distinct files, all 32 MiB remained held. Both the creator-exec and creator-exit tests returned 42 from the surviving child’s inherited mapping. The creator-exit test collected while the child was blocked and then mapped a fresh file before checking the child’s bytes.

The first lifetime prototype took 368.10 ms on browser launch 16 and peaked at 882.19 MiB. Its best-fit control took 393.31 ms and peaked at 936.79 MiB. Apple took 211.60 ms and peaked at 720.80 MiB. The combined variant is built with `python3 benchmarks/elf-ownership/build-experiment.py --best-fit --shared-lookup --shared-lifetime`. It passed all six lifetime probe modes, all eight browser compatibility cases, runtime and executable checks in direct and forced-extent modes, and the fork and failed-exec rollback checks. Concurrent exec and exhaustive shared-address-space clone coverage remain open.

In separate fresh VMs the combined build took 380.35 ms for JavaScript, versus 386.55 ms for the original ownership kernel and 332.30 ms for preloaded Apple. Peak footprints were 571.8, 570.5 and 963.4 MiB. The headful screenshot took 553.85, 366.00 and 335.45 ms respectively, with peaks of 642.7, 646.9 and 990.7 MiB. [Single-launch trials](combined-single-launch.csv).

With a fresh profile each time, six VMs per platform measured launch 16 at 356.19 ms and a lifetime peak of 877.16 MiB on the combined build. The original ownership kernel took 390.16 ms and peaked at 1,083.76 MiB. Apple took 203.52 ms and peaked at 720.76 MiB. This is an 8.7% time reduction and a 19.1% peak reduction against the ownership control. [Shared-backing probe checks](backing-checks.csv).

The same combined build completed 39, 39 and 38 consecutive launches in a longer run. Two VMs aborted on allocation failure during minor GC and one reported an out-of-memory exception. Three Apple VMs completed all 64. The combined guest’s lifetime peak at failure was 1,191–1,199 MiB and Apple’s at successful completion was 845 MiB. Every completed launch used a fresh profile and verified the DOM result. [Long-run results including failures](long-browser-runs.csv).

A delayed placement variant keeps Kykeon’s original allocator until the first sweep actually releases backing bytes, then switches to best fit. Build it with `python3 benchmarks/elf-ownership/build-experiment.py --recycled-fit --shared-lookup --shared-lifetime`. In its six-VM batch, launch 16 took 370.82 ms and peaked at 888.40 MiB, versus 397.56 ms and 1,081.75 MiB with the original ownership kernel. Apple took 210.33 ms and peaked at 720.65 MiB. The first screenshot took 369.65 ms versus 378.45 ms for the original ownership kernel and 336.05 ms for preloaded Apple. Its 629.0 MiB peak was above the ownership kernel’s 601.3 MiB. [Fresh-VM measurements](recycled-single-launch.csv).

Three diagnostic VMs sampled the free-list layout immediately before allocating Chromium’s ELF image. At the four allocations in the first headless launch, 14–28 MiB of free memory lay outside the largest contiguous run. Later headless launches had 364–1,392 MiB outside that run. The layout provides a reason to test placement changes after the first launch. [Allocator samples](allocator-layout.csv).

Single-VM controls completed all 64 launches when reusing one profile (418 ms on launch 64, 1,125 MiB peak) or requesting full major collection and a backing sweep every fourth fresh-profile launch (431 ms, 1,201 MiB). Combining profile reuse and maintenance gave 405 ms and 966 MiB. Apple with profile reuse took 188 ms and peaked at 687 MiB. The explicit maintenance control exercised both operations together. [Per-launch controls](long-profile-controls.csv).

A separate experiment cleared 16 KiB-aligned dirty free interiors of at least 4 MiB after a successful backing sweep, using the zero-rebinding tender. The 16-launch peak fell from 879.40 to 814.50 MiB, but launch 16 slowed from 365.20 to 382.27 ms. Apple in the same batch took 207.63 ms and used 720.75 MiB. The `trim-shared` rows include all six VM orders. [Individual measurements](browser-runs.csv).

#### Managed heap pressure over 64 launches

The `--collect-under-pressure` experiment adds a full major collection before an already-due backing sweep when the managed heap reaches 64 MiB. Use it with `--best-fit --shared-lookup --shared-lifetime`. Both VMs completed all 64 fresh-profile launches using ordinary wait calls. Launch 64 took 511 and 507 ms. Lifetime peaks were 1,146 and 1,126 MiB. Each VM performed 57 explicit collections totaling 2.25 and 2.24 seconds respectively, with the final collection taking about 66 ms. In the preceding fresh-Apple control, launch 64 took 204 ms and peaked at 845 MiB across three VMs. [Browser launches](pressure-collection.csv) and [individual collections](collection-pauses.csv).

Two instrumented VMs inventoried named memory files without forcing collection. After 38 fresh profiles, each held 4,674 profile files, totaling 93.6 MiB of content in 106.2 MiB of buffers. Other named memory files used 12.6 KiB. Neither VM found an entirely zero buffer of 64 KiB or larger in this inventory. The managed heaps occupied 348 and 327 MiB at this checkpoint. Heap size includes free space and objects outside this inventory. The VMs failed after launches 38 and 39 respectively. These measurements favor examining profile retention and the rest of the managed heap before optimizing whole zero-filled named buffers. [Per-checkpoint inventories](managed-file-inventory.csv).

#### Disposable browser profiles

The repeat driver accepts `dom-cleanup 64` to create a unique temporary profile for each browser process, verify the DOM and successful exit, then delete its profile tree and captured output before the next launch. The timing spans exec to browser exit. Cleanup happens between measurements and is included in the lifetime VM peak. The original `dom` mode retains each profile. Both modes default to four launches when the count is omitted.

Across two batches, all four Solo5 VMs using the combined kernel and all four fresh Apple VMs completed 64 launches with cleanup. Launch-64 medians for Solo5 were 406 and 425 ms and the lifetime peaks were 1,162 and 1,155 MiB. Apple took 202 and 200 ms and peaked at 688 MiB in each batch. Keeping all 64 profile directories had previously cost Apple 845 MiB. Summing the 64 exec-to-exit intervals in each VM gave a median of 24.71 seconds on Solo5 and 13.57 seconds on Apple across both batches. Releasing disposable profiles allowed the combined Solo5 build to finish without explicit major collections, but its measured peak remained high. [All launches](disposable-profiles.csv).

With profiles retained, another guest lowered the runtime’s major-heap space-overhead setting from 300 to 60 at the first due backing sweep above 64 MiB of managed heap. The ordinary incremental collector ran without forced full collections. The two guests completed 56 and 58 launches before allocation failed, with peaks of 1,206 and 1,201 MiB. The earlier unchanged combined build reached 38–39, and the explicit major-collection build reached 64. [Every completed launch and the VM exit status](paced-heap.csv).

Keeping the full collection and requiring at least another 24 MiB of major-heap allocation between explicit collections completed 64 retained-profile launches in both VMs. They performed 44 and 43 full collections totaling 1.86 and 1.83 seconds. Launch 64 took 499 and 508 ms with peaks of 1,140 and 1,119 MiB. The always-collect pressure experiment had taken 511 and 507 ms with 57 collections per VM. These two trials establish a smaller total pause cost, while the last-launch timings overlap. [Launches](allocation-paced-collection.csv) and [collection durations](allocation-paced-pauses.csv).

Restricting zero-page replacement to the single largest eligible dirty range per successful backing sweep brought the 16-launch peak from 881.82 to 819.98 MiB. Launch 16 slowed from 366.94 to 381.50 ms. Apple measured 205.65 ms and 720.68 MiB. As in the all-range experiment, the runner preserves guest permissions when replacing host pages. [Six-VM results under `trim-largest`](browser-runs.csv).

A further lifetime check starts a process with `CLONE_VM | SIGCHLD`. The child creates and maps a file after the clone, closes its descriptor and exits. The parent waits, requests collection on the experimental kernel, maps and overwrites another file, and reads 42 through the original mapping. The Linux control, ordinary Solo5 release and combined experimental kernel passed. This exercises a mapping created by the child after VM sharing begins. [Guest probe](shared-file-lifetime.c).

#### Narrowing the shared backing lookup by address

An experimental 64 KiB address-chunk bitmap conservatively marked every chunk covered by a registered low backing. An unmap outside the marked chunks could skip the registry fold. A check against the reference lookup caught a missing registration hook in the first prototype. With the hook on the mapping provider's active native binding, the checked build passed six shared-file probes and compared membership at every low unmap across sixteen successive browser launches. Six VMs per platform then measured the bitmap at 367.44 ms and 887.58 MiB on launch 16, versus 365.67 ms and 880.43 MiB with the combined control. Apple took 207.92 ms and 720.61 MiB. [Individual results under `chunks`](browser-runs.csv).

An exact index kept candidate inode IDs per 64 KiB chunk and removed a file’s IDs when its backing was reclaimed. The checked lookup still inspected the live registry and tested the page against the actual backing range. A diagnostic compared the indexed and full membership results at every low unmap through six file-lifetime cases and sixteen full browser launches. In six timed VMs, launch 16 took 362.65 ms with the index and 367.15 ms with the combined control. Peaks were 877.73 and 871.28 MiB. Apple measured 208.27 ms and 720.80 MiB. [Individual results under `inodes`](browser-runs.csv).

On the release kernel itself, substituting only the checked per-inode witness for the registry flatten gave 410.3 ms on headless JavaScript versus 408.1 ms on the release and 341.1 ms on preloaded Apple. Respective lifetime peaks were 571.4, 571.2 and 963.1 MiB. For the verified first frame the same builds took 383.1, 388.75 and 334.6 ms and peaked at 615.4, 658.8 and 990.8 MiB. Each case used 12 timings and three separate footprint trials. All 90 launches passed, as did the candidate's seven shared-file probes and the runtime and executable probes in both archive modes. [Single-launch measurements](release-witness.csv).

#### Where later launches spend CPU time

Four VMs running the combined kernel sampled the program counter from the preceding process exit through the end of launches 2, 8 and 16. Samples in symbols belonging to the allocator policy increased from 49 of 1,901 (2.6%) to 66 of 1,909 (3.5%) and 87 of 2,012 (4.3%). At launch 16, 22 samples were in free-range insertion. Native memcpy samples declined from 72 to 56 to 54. At launch 16, 25 of those 54 copies returned to `lx_poke_ba` and 17 to `snap_intern`. Each count estimates time spent at the sampled instruction. Counts attributed to guest ELF code or unresolved symbols remain in the denominator. [Per-VM sampled symbols](startup-age-samples.csv) and [callers of the native copy routine](startup-age-copy-callers.csv).

A placement experiment remembered the last selected address for allocations of at least 64 KiB in a 256-slot table. It reused an address only for the same alignment and rounded size after the allocator confirmed the entire extent was free. Otherwise it used best fit. On launch 16 it reduced lifetime peak from 883.65 to 870.69 MiB, while time rose from 365.79 to 372.17 ms. Fresh Apple in this batch took 212.06 ms and peaked at 720.62 MiB. [All six platform orders under `hint`](browser-runs.csv).

#### Coalescing free ranges on release

A native prototype inserted the newly freed range and merged its adjacent neighbors while reusing the rest of the existing list. It assumes the input is already coalesced. A diagnostic compared its entire output list with the reference on every release in sixteen successive browser launches and seven shared-file tests. In a separate six-VM timing batch, launch 16 took 362.93 ms versus 365.13 ms on the combined kernel and 211.93 ms on Apple. Lifetime peaks were 884.20, 882.09 and 720.79 MiB. [Individual observations under `neighbor`](browser-runs.csv).

The checked Soma variant `--reuse-merge` scans for adjacent ranges and reuses the existing suffix when it stays unchanged. Its proof establishes equality to the original coalescing function for every input list, including unnormalized lists. To build it on the same guest, use `python3 benchmarks/elf-ownership/build-experiment.py --best-fit --reuse-merge --shared-lookup --shared-lifetime`. [Allocator change and proof](reuse-merge.patch).

Launch 16 on the checked suffix-reuse kernel took 365.52 ms and peaked at 882.42 MiB. Its combined control took 365.57 ms and peaked at 875.71 MiB. Apple took 211.83 ms and peaked at 720.64 MiB. Six VMs per platform ran all 16 launches and the seven lifetime checks also passed on the checked variant. [Per-launch results under `persistent`](browser-runs.csv).

#### Kernel and application time on repeated launches

Three fresh VMs per platform ran the same 16-launch DOM fixture on one vCPU. The Solo5 diagnostic interrupted the vCPU approximately every 0.5 ms and read the saved PSTATE exception level. For each browser launch we multiplied its exec-to-exit time by the observed EL0 and EL1 sample fractions. Linux recorded changes in whole-VM user, system (including IRQ), and idle (including I/O wait) ticks around each launch from `/proc/stat`. The guest clock tick was 10 ms. Each entry below averages launches 2–16 within one VM, reducing Linux tick rounding effects.

| Platform and VM | Wall time (ms) | EL0 estimate or Linux user (ms) | EL1 estimate or Linux system (ms) | Linux idle (ms) |
|---|---:|---:|---:|---:|
| Solo5 1 | 376.9 | 141.0 | 235.9 | — |
| Solo5 2 | 362.0 | 137.4 | 224.6 | — |
| Solo5 3 | 362.5 | 140.3 | 222.1 | — |
| Apple 1 | 213.4 | 130.7 | 63.3 | 16.7 |
| Apple 2 | 211.6 | 129.3 | 62.7 | 18.0 |
| Apple 3 | 210.5 | 127.3 | 63.3 | 17.3 |

The user-mode estimates are close across platforms. Most of the observed gap lies on the kernel side. Solo5’s estimate apportions elapsed time from interrupt samples and can include idle time, host delays and sampling overhead. Linux reports accounted CPU time across its VM. The two columns therefore help locate the difference but do not directly measure an exact excess kernel CPU cost. [Samples and tick deltas for all 96 launches](cpu-modes.csv).

An independent diagnostic used the guest’s virtual counter on either side of each native entry to user mode. It attributed the time until the *next* entry to the preceding synchronous exception, including any intervening scheduling, deferred callbacks, or native pager work. A driver marker started and stopped counting around each launch. The counters also include transition overhead. The three VMs averaged 141.4–141.6 ms inside user-entry slices and 221.5–222.9 ms between slices on launches 2–16. This independently corroborates the exception-level sampling.

The largest mean intervals following individual classes of traps were `epoll_pwait` (35.0 ms, about 4,536 calls per launch), `mmap` (28.9 ms, 1,660 calls), lower-level data aborts (21.3 ms, 17,202 faults), `clone` (20.3 ms, 115 calls) and `futex` (12.1 ms, 2,315 calls). Counts include calls from Chromium descendants. The CSV uses arm64 Linux syscall numbers, 512 plus the AArch64 exception class for other traps, and `user-slice` for all user entries combined. [Guest-counter results from all 48 launches](exception-intervals.csv).

#### Epoll, timer lifetime and faults

Across three instrumented VMs, launches 2–16 averaged 4,537 dead-watch filters (3.42 ms) and 12,966 readiness scans (10.66 ms) per launch. The filters saw about 32,853 entries and removed zero in this workload. The timer-list fold took 0.06 ms. In the CSV, slots 0–2 measure filter, scan and fold respectively. Slots 3–5, 6–8 and 9–11 cover zero, infinite and positive timeouts, with outcomes pending, synchronously empty and otherwise resolved in each group. The latter nine include nested filter and scan time. [Per-launch epoll counters](epoll-scans.csv).

Two checked Soma implementations specialized the dead-watch filter. The tagged action took 362.10 ms on launch 16 versus 357.63 ms for its control. The pure callback took 362.72 ms versus 365.29 ms. Neither reduced the median lifetime peak. [Batches epoll-live and epoll-predicate](browser-runs.csv).

An experimental OCaml adapter kept one underlying sleep promise per finite wait across unrelated wakeups. It canceled the outstanding timer when the wait settled. The median launch-16 time changed from 365.36 to 363.63 ms and peak footprint from 893.12 to 862.33 MiB. Apple measured 209.80 ms and 720.58 MiB. Two longer runs recorded 42 and 43 launches before exiting unsuccessfully, versus 40 in both control runs. Both Apple VMs completed 64 launches. These results keep the adapter experimental. [16-launch timings and footprint](browser-runs.csv) and [64-launch trials and exit codes](timer-endurance.csv).

High-address writes with a level-three translation fault accounted for roughly 14,149 traps and 16.53 ms following those traps per warm launch. In a separate trace, roughly 6,939 such writes were to the 4 KiB page immediately after the last one observed for the same page-table root. Stride classes 0–6 denote first observation or root-cache collision, same page, next page, previous page, other page within 16 KiB, other page within 64 KiB, and all other cases. Linux reported about 19,639 minor faults and zero major faults in reaped children per warm launch. The Linux counters and Solo5 architectural exceptions measure different events. [Decoded Solo5 data aborts](data-aborts.csv), [write address strides](write-fault-strides.csv) and [Linux child and VM counters](linux-vm-counts.csv).

A separate one-line change to Mirage's timer queue discarded already canceled sleepers before insertion. On six VMs per platform, the median peak fell from 876.47 to 858.12 MiB and the sixteenth launch slowed from 363.43 to 368.62 ms. Apple measured 720.77 MiB and 207.76 ms. The runtime and executable probes passed under both archive modes. [Timer queue change](skip-canceled.patch) and [individual launches under skip-canceled](browser-runs.csv).

The same queue change on the shipping kernel took 404.2 ms and 573.0 MiB for JavaScript, versus 401.45 ms and 573.0 MiB on the release control. Its verified frame took 422.5 ms and 635.0 MiB versus 390.0 ms and 660.4 MiB. Preloaded Apple measured 342.85 ms and 962.7 MiB for JavaScript, and 336.3 ms and 992.1 MiB for the frame. All 90 runs passed. A separate finite-wait probe generated unrelated eventfd traffic. The combined control, both timer variants and Linux all returned an empty result after 40 ms and delivered the watched descriptor when signaled. The release retains its original timer queue. [Single-launch observations](release-skip.csv).

#### Allocation following guest traps

A diagnostic sampled the single OCaml domain's cumulative minor-heap word count on both sides of each entry into EL0. It used the runtime's counter plus the used portion of its current minor heap. The difference between returning from EL0 and entering it again was charged to the preceding trap. This includes intervening callbacks, scheduling and work for other processes. Three VMs per kernel each ran 16 verified calculator launches. The CSV preserves per-launch totals with eight bytes per word. [Allocation by preceding trap](trap-allocation.csv).

Across launches 2–16, the combined control allocated 1,414 MiB per launch. The largest individual trap category was epoll_pwait at 384 MiB, followed by mmap at 108 MiB and high-address level-three write translation faults at 102 MiB. These figures measure cumulative allocation traffic. The VM reuses that storage across collections.

A checked Soma variant installs the page mapping, records the frame on success and returns it through one interpreter action. A failed map raises the same guest fault before the resident-page table is written. Its high-write-fault intervals allocated 99 MiB per launch, with 1,415 MiB across all categories. Static and PIE executable checks and the runtime probes passed in the ordinary and forced archive modes. In the first six-VM batch, the sixteenth launch took 356.42 ms and peaked at 865.00 MiB, versus 363.61 ms and 883.67 MiB on its combined control. Apple measured 207.64 ms and 720.69 MiB. [Soma change and checked properties](../../soma/page-publication.patch) and [launches under map-publish](browser-runs.csv).

A second run in all six platform orders narrowed the page publication difference to 365.77 versus 366.80 ms and 876.20 versus 878.84 MiB. Apple measured 212.07 ms and 720.75 MiB. This repeat offers little support for the magnitude of the first run's gain. [Individual launches under map-repeat](browser-runs.csv).

Sampling the OCaml allocation counter immediately around the epoll table operations put 45.97 MiB per warm launch inside the dead-watch filter, 104.98 MiB inside readiness scans, and 0.13 MiB inside the timer list fold. Zero-timeout synchronous dispatch accounted for 97.07 MiB on empty returns and 56.62 MiB on ready or error returns. These dispatch totals include nested operations, whereas scans can also run after a wakeup. Small amounts of measurement allocation are included. [Per-launch allocation counters with the same slots as the epoll timing probe](epoll-allocations.csv).

Sampling minor allocations on launches 2 and 16 in three additional VMs attributed 17,106 samples by their first stack slot. Sampling probability was one per 65,536 allocated words, with up to 12 frames. The readiness entry callback accounted for 470 samples, the runtime continuation for 438, the browser entry dispatcher callback for 429, and the packet adapter's driver callback for 324. The sample covers the whole launch, including callbacks that run after a syscall returns. [Samples per VM and allocation site](managed-allocation-sites.csv).

Fusing the poll, generation and ready transitions in the Soma readiness interpreter gave 367.27 ms on launch 16 versus 369.31 ms on its control, while footprint rose to 887.98 from 876.82 MiB. Apple measured 207.96 ms and 720.67 MiB. The three fused transitions have checked equalities to the original sequences. [Checked change](ready-steps.patch) and [launches under ready-steps](browser-runs.csv).

On the release image with only page publication changed, headless JavaScript took 404.15 ms and peaked at 572.7 MiB, versus 404.95 ms and 573.4 MiB on the release control. The verified screenshot took 368.10 ms and 614.7 MiB versus 373.35 ms and 624.6 MiB. Preloaded Apple took 341.0 and 340.15 ms, with respective peaks of 962.6 and 990.8 MiB. All 90 trials passed. The eight cross-platform browser compatibility cases also passed, including pixel comparison. [Individual release observations](release-publish.csv).

Seven arm64 syscalls, including epoll_pwait and futex, always fall through the browser's packet and Unix stream socket adapters. A routing experiment called their existing fallback after the ordinary rejection check. The packet and stream verification suites checked fallthrough for each of the seven numbers. This experiment only changes dispatch inside those socket adapters.

On the repeated-launch kernel, launch 16 took 367.97 ms versus 367.86 ms on its control, while the median peak fell to 879.38 from 887.69 MiB. Apple took 209.59 ms and peaked at 720.66 MiB. In a separate release-image batch the candidate and control took 393.4 and 398.1 ms for JavaScript and 385.05 and 419.55 ms for the frame. The corresponding candidate/control peaks were 571.7/573.1 MiB and 611.4/613.7 MiB. Preloaded Apple took 341.05 and 336.75 ms and peaked at 963.1 and 990.7 MiB. All 90 release-image trials passed. The screenshot result is from one batch. [Soma routing experiment and fallthrough checks](socket-route.patch), [repeated launches under socket-route](browser-runs.csv) and [fresh release trials](release-route.csv).

#### Allocations still live after 16 browser launches

Three VMs running the combined kernel with page publication sampled managed allocations from the start of launch 2 through the end of launch 16. The sampling rate was one per 8,192 words. Each VM then stopped sampling, performed two full major collections and counted samples with no deallocation callback. The three counts were 963, 1,001 and 977, equivalent to roughly 60–63 MiB of surviving sampled-period allocations per VM. Of the 2,941 surviving samples, 1,985 came from Bytes.make and 292 directly from Mirage_sleep.ns. This diagnostic covers the managed heap. Profile files were retained. [Surviving samples by allocation stack](surviving-allocations.csv).

A separate unprofiled build counted entries in the Mirage timer heap and the pending timer list at each launch boundary. After launch 16, the heaps held 106,669–113,191 entries. Only 596–645 per VM were live. The remaining 106,024–112,569 entries were already canceled. The pending list held another 352–2,227 entries. The runtime removes canceled roots as they reach the heap minimum, so canceled long deadlines can remain behind an earlier live deadline. [Counts for each launch and VM](sleep-queue.csv).

A timer-queue experiment inspects the heap after it reaches 2,048 entries. If more than half are canceled, it rebuilds the heap from live timers at their original deadlines. The next inspection waits until size reaches the larger of 2,048 or twice the surviving size. It also drops canceled pending timers before insertion. An isolated test canceled 20,000 queued timers, kept 512 live timers across 128 deadlines, and checked every live promise before and after its deadline. Timers with equal deadlines were checked as a group.

At launch 16 the candidate queues contained 899–1,178 entries, including 313–528 canceled entries. In six timed VMs per platform the median lifetime peak fell from 878.63 to 862.99 MiB while the sixteenth launch slowed from 359.29 to 365.14 ms. Apple measured 720.82 MiB and 204.38 ms. This change is experimental. [Queue change](timer-sweep.patch), [queue occupancy](sleep-queue.csv) and [per-launch results under timer-sweep](browser-runs.csv).

With fresh profiles retained, two VMs using the timer sweep completed 44 and 43 launches before allocation failure, versus 38 in both combined control VMs. Both Apple VMs completed all 64. In a guest finite-wait check, the sweep kernel delivered the watched descriptor in 26 ms and returned an empty result after the requested 40 ms under unrelated eventfd traffic. [Long-run timings, lifetime peaks and process exit status](timer-sweep-endurance.csv).

On fresh VMs with the shipping page-publication kernel, adding the timer sweep took 397.25 ms for JavaScript and 364.8 ms for the verified frame. The unmodified release took 398.75 ms and 373.0 ms. The respective sweep/control footprints were 571.0/570.4 MiB and 622.5/639.6 MiB. Preloaded Apple took 340.85 and 333.6 ms and peaked at 962.5 and 989.3 MiB. All 90 trials passed. [Fresh-VM timer sweep comparison](release-sweep.csv).

#### Profile files at 4 KiB granularity

Three VMs with the combined page-publication kernel inventoried all reachable in-memory regular files below the 16 retained browser profiles after the last process exited. Each VM held 39.42 MiB of logical content in 44.72–44.73 MiB of backing buffers. Although earlier inventories found no large entirely zero buffers, 24.39 MiB consisted of all-zero blocks within files. The GPUCache, DawnGraphiteCache and DawnWebGPUCache directories accounted for most of those zero bytes.

A diagnostic compared the contents of each 4 KiB block, including short end blocks, for exact string equality across the profiles. Distinct blocks totaled 1.44–1.46 MiB per VM. This measures an upper bound on potential backing savings before metadata, private writes and any cost of sharing. It does not measure a reduction in VM footprint. [File counts and byte totals by cache directory](profile-page-inventory.csv).

A checked Soma VFS experiment retained doubling below 4 KiB and grew existing buffers above that threshold by 25%, or to the requested length when larger. Six VMs per platform verified all 16 DOM results. The final launch took 368.17 ms and peaked at 883.07 MiB, versus 369.72 ms and 877.44 MiB with doubling. Apple took 205.65 ms and peaked at 720.64 MiB. The lower growth factor did not reduce VM peak footprint. [VFS policy experiment](file-growth.patch) and [per-launch data under file-growth](browser-runs.csv).

#### Chromium shader disk cache on fresh profiles

The repeated-launch driver accepts `dom-no-shader-cache 16` to run the existing DOM test with Chromium's GPU shader disk cache disabled. Four VMs per platform and flag setting ran 16 browser processes with 16 new profiles. Both platforms used the same binary and flag. Every launch verified 42 and a successful exit. After each VM's final launch an inventory checked the index and data_1 files in each of the three GPU cache directories. All 96 files appeared with caching enabled (24.39 MiB total) and none appeared with it disabled.

| Platform | Shader disk cache | Launch 16 (ms) | Lifetime peak (MiB) | Mean time of launches 2–16, median across VMs (ms) |
|---|---|---:|---:|---:|
| Combined Solo5 with page publication | Enabled | 369.57 | 879.10 | 357.96 |
| Combined Solo5 with page publication | Disabled | 358.75 | 819.01 | 351.79 |
| Fresh Apple Container | Enabled | 210.28 | 721.01 | 208.86 |
| Fresh Apple Container | Disabled | 210.45 | 705.19 | 208.70 |

The footprint covers a VM's entire lifetime. The setting only controls disk persistence of GPU shader cache entries. [Individual timings, footprints and file counts](shader-cache-runs.csv).

Two longer VMs per configuration retained each new browser profile. With the disk cache enabled the combined Solo5 kernel completed 39 and 38 launches before allocation failure. Disabling the shader disk cache extended both runs to 56. Both Apple configurations completed all 64. Apple peaked at 843.91–844.99 MiB with caching and 782.70–783.41 MiB without. Solo5 peaked at 1,183–1,198 MiB near failure across the four runs. The different launch counts limit comparisons of those lifetime peaks. [Per-launch timings, VM peaks and exit codes](shader-cache-endurance.csv).

Using one persistent profile for all 16 launches changed the result. With the cache enabled versus disabled, Solo5 launch 16 took 342.20 versus 344.21 ms and peaked at 805.45 versus 805.22 MiB. Apple took 185.96 versus 184.14 ms and peaked at 681.94 versus 681.35 MiB. Both platforms created six monitored cache files (1.52 MiB) with the cache enabled. The larger savings in the fresh-profile workload came from avoiding many copies. [Per-launch shared-profile results](shader-reuse-runs.csv).

Fresh-VM headful tests used the shipping kernel and the same Xvfb digit verifier on both platforms. On Solo5, disabling shader disk caching changed the median from 463.4 to 372.8 ms and peak footprint from 613.5 to 637.1 MiB. Preloaded Apple changed from 340.85 to 330.8 ms and 990.6 to 990.8 MiB. All 60 trials passed. The first-frame latency of this fixture has varied substantially between batches. [Per-frame results](shader-frame.csv).

#### Collection on managed-heap growth

Build the experimental kernel with `python3 benchmarks/elf-ownership/build-experiment.py --best-fit --shared-lookup --shared-lifetime --collect-on-heap-growth`. At an already-due backing sweep, it requests a full major collection when the managed heap first reaches 192 MiB. Subsequent collections require another 32 MiB above the heap size observed at the previous trigger. `--collect-under-pressure` retains its earlier 64 MiB policy. The new build command reproduced the benchmarked guest byte for byte.

With shader disk caching disabled, all four Solo5 VMs across two batches completed 64 retained-profile launches. The initial pair triggered 3 and 4 full collections. In the interleaved repeat, both triggered 4, totaling 227 and 220 ms per VM. Launch 64 took 422.96 and 417.69 ms, and lifetime peaks were 1,148.41 and 1,160.42 MiB. The two matched Apple VMs completed 64 at 199.92 and 203.95 ms, with peaks of 782.85 and 782.95 MiB. The same experimental Solo5 kernel with shader disk caching enabled completed only 54 and 53 launches. With shader caching disabled but without explicit collection, the preceding two runs had each completed 56. [All launches and exit statuses](shader-cache-collection.csv) and [collection triggers and durations](shader-cache-pauses.csv).

#### VM footprint between launches

Two VMs per platform ran 64 headless JavaScript launches each with the shader disk cache disabled. Each launch retained its new profile, computed 42 and exited successfully. The guest driver paused for 250 ms before the first launch and after selected exits. During each pause the macOS sampler waited at least 50 ms after observing the marker, then read the VM process's current physical footprint with `proc_pid_rusage`. The run order was Solo5, Apple, Apple, Solo5. Both guests had one vCPU and 4 GiB of configured memory. Solo5 used the experimental heap-growth kernel above. Apple began each VM with a fresh filesystem cache.

| Completed browser launches | Solo5 idle footprint (MiB) | Apple idle footprint (MiB) |
|---:|---:|---:|
| 0 | 88.9 | 244.3 |
| 1 | 569.9 | 673.9 |
| 4 | 662.5 | 683.5 |
| 8 | 718.9 | 690.8 |
| 16 | 813.5 | 704.6 |
| 64 | 1,151.9 | 782.6 |

The table averages the two VMs per platform. Solo5's initial memory advantage had reversed by launch eight. From the first exit to the last, the idle footprint grew by 582.0 MiB on Solo5 and 108.7 MiB on Apple. The samples include retained profiles and kernel caches. They do not distinguish live allocations from previously touched guest pages that the host continues to back. [Per-VM samples and launch timings](heap-growth-idle.csv) and [guest driver changes for this measurement](idle-checkpoints.patch).

A separate four-VM experiment tested clearing the 16 KiB-aligned interiors of dirty free ranges after a growth-triggered full collection and backing sweep. It skipped interiors smaller than 4 MiB and limited each pass to 64 MiB. Both arms used the same [experimental zero-remapping tender](../host-zero-remap.patch). All four VMs completed 64 launches. Across the four collections in each candidate VM, the passes found a total of 10.78 and 27.39 MiB to clear. The candidate peaked at 1,105.81 and 1,101.85 MiB, versus 1,099.64 and 1,107.36 MiB in the controls. Mean time for launches 2–64 was 395.98 and 396.58 ms with trimming versus 393.16 and 395.76 ms without. This policy yielded no repeatable memory saving. [All 256 timings and four VM peaks](heap-growth-trim.csv).

A six-VM comparison isolated the host page-remapping change. Both Solo5 configurations ran the same heap-growth guest image with ordinary backing sweeps. All three configurations ran the same 64 verified launches and retained all profiles. The second set reversed the platform order.

| Platform | VM 1, mean launches 2–64 (ms) | VM 2, mean launches 2–64 (ms) | VM 1 lifetime peak (MiB) | VM 2 lifetime peak (MiB) |
|---|---:|---:|---:|---:|
| Solo5, standard tender | 420.97 | 420.15 | 1,167.06 | 1,166.41 |
| Solo5, zero-remapping tender | 433.65 | 433.30 | 1,068.46 | 1,102.24 |
| Apple Container | 223.66 | 224.52 | 782.83 | 782.55 |

[All 384 per-launch timings and six VM peaks](heap-growth-zero-remap.csv).

#### Tighter major-heap sizing at startup

Two Solo5 VMs per setting used the heap-growth collection kernel, standard tender and shader-cache-disabled fixture. The candidate changed the initial OCaml GC space-overhead setting in the staged kernel from 300 to 60. The 16 MiB nursery, 192 MiB initial collection threshold and 32 MiB growth interval stayed fixed. The second set reversed the three-platform order. Each VM completed 64 separate browser launches, retained all profiles, verified 42 at every exit and exited successfully.

| Platform | VM 1, mean launches 2–64 (ms) | VM 2, mean launches 2–64 (ms) | VM 1 peak (MiB) | VM 2 peak (MiB) |
|---|---:|---:|---:|---:|
| Solo5, overhead 300 | 389.08 | 387.28 | 1,142.77 | 1,147.71 |
| Solo5, overhead 60 | 392.58 | 392.92 | 1,033.38 | 1,044.81 |
| Apple Container | 212.73 | 208.11 | 783.30 | 783.20 |

The tighter setting saved 109.39 and 102.90 MiB. It reached the explicit collection trigger twice per VM (123 and 120 ms in total), versus four times under the control (193 and 226 ms). These pause counts omit the runtime's ordinary incremental GC work. Mean startup still rose by 3.50 and 5.64 ms. The shipping policy uses 300. [All 384 timings, peaks and exit statuses](growth-60-launches.csv).

#### Releasing a canceled timer's promise

Mirage's timer queue keeps a canceled entry until the scheduler removes it. The experimental patch drops that entry's reference to the Lwt wakener at cancellation. Live entries retain their original wakener and deadline. In an isolated OCaml check with a fixed clock, all 20,000 canceled promises remained reachable through queued entries after major GC on the control. On the candidate zero remained reachable, and a separate live timer still resolved. In the guest, an epoll wait timed out in 40 ms and another delivered the watched descriptor in 26 ms under unrelated eventfd traffic.

Two persistent VMs per platform and configuration ran the shader-cache-disabled fixture 64 times per VM. Both Solo5 images used the same heap-growth policy with a space overhead of 300 and the standard tender. Each VM retained all profiles and checked every JavaScript result and exit.

| Platform | VM 1, mean launches 2–64 (ms) | VM 2, mean launches 2–64 (ms) | VM 1 peak (MiB) | VM 2 peak (MiB) |
|---|---:|---:|---:|---:|
| Solo5, control | 389.89 | 387.26 | 1,149.88 | 1,158.80 |
| Solo5, release canceled timer wakener | 388.08 | 385.57 | 1,147.10 | 1,128.75 |
| Apple Container | 210.01 | 210.14 | 782.69 | 782.86 |

The candidate triggered three explicit full collections per VM versus four on each control. The mean latency difference was under 2 ms and the peak saving varied from 2.78 to 30.05 MiB. [Mirage experiment](drop-waker.patch) and [individual measurements](growth-waker-launches.csv).

A separate release-image comparison applied just the canceled-wakener patch to the shipping guest. Against its unchanged control, headless JavaScript took 385.70 versus 387.65 ms and peaked at 567.5 versus 567.8 MiB. The verified Xvfb frame took 362.25 versus 363.25 ms and peaked at 613.3 versus 611.7 MiB. Preloaded Apple measured 332.70 and 327.05 ms, with peaks of 962.5 and 990.4 MiB. Each result is the median of 12 timings or three separate VM peak measurements. All 90 trials passed. The measured latency differences were small relative to run-to-run variation. [Fresh-VM comparison](release-waker.csv).

#### Managed allocations surviving launches 49–64

Three VMs used the heap-growth kernel, space overhead 300, ordinary timer queue and disabled shader disk cache. Each ran the 64-launch retained-profile fixture successfully. At the start of launch 49 the guest enabled OCaml allocation sampling at one sample per 8,192 words. After launch 64 it stopped sampling, performed two full major collections and counted sampled words without a deallocation callback. Across the three VMs there were 650, 646 and 602 live samples from this window, representing approximately 40.6, 40.4 and 37.6 MiB. The estimates cover only managed allocations made during the final 16 launches and still live at the end.

Byte-buffer creation accounted for 935 of 1,898 live samples (49.3%). Timer creation in Mirage_sleep.ns accounted for 295 (15.5%). Mapping protection accounted directly for 111 samples. The byte-buffer stacks point into the generic syscall effects runner, so identifying the files or kernel objects retaining them requires additional instrumentation. [Sample counts by allocation site and callers](late-surviving-allocations.csv).

#### Profile buffers after launch 48 and launch 64

Three separate heap-growth guests inventoried reachable in-memory VFS files immediately before launch 49 and after launch 64. All 192 headless runs retained their profiles, verified 42 and exited successfully with shader disk caching disabled. The walker counted each inode once. It grouped files by profile number and counted backing array capacities independently of logical file sizes.

The final 16 profiles added 1,728 files with 13.65 MiB of logical content in 18.88 MiB of backing arrays per VM. Earlier profile totals stayed constant within each VM. The 18.88 MiB is close to the independently sampled 18.6–20.3 MiB allocated by Bytes.make during those launches and still live at the end. This agreement suggests a major source of the byte buffers, although the two diagnostics did not match object identities. Across all 64 profiles, buffer capacity reached 75.50 MiB. Arrays with distinct (logical size, full backing-array contents) pairs totaled 41.63–41.64 MiB, before any sharing metadata or private writes.

Empty files in the last 16 profiles still held 2.38 MiB of backing. History-journal alone retained 1.13 MiB despite its zero logical length. Web Data held a further 1.13 MiB beyond its logical end. [Per-file counts, logical lengths, capacities and distinct totals](late-file-capacity.csv).

A checked Soma VFS experiment dropped an in-memory file's backing array when truncating to zero and the array occupied at least 32 KiB. Smaller arrays retained their capacity for reuse. The driver used a new Chromium profile each time. A separate diagnostic VM measured 71.00 MiB of profile buffers after 64 launches, down from 75.50 MiB. History-journal's capacity fell to zero in all 64 profiles. Other empty files together retained 5.00 MiB. These counts describe named VFS buffers after exit.

| Platform | VM 1, mean launches 2–64 (ms) | VM 2, mean launches 2–64 (ms) | VM 1 peak (MiB) | VM 2 peak (MiB) |
|---|---:|---:|---:|---:|
| Solo5, control | 390.58 | 392.72 | 1,159.25 | 1,169.71 |
| Solo5, drop large empty buffers | 390.88 | 394.43 | 1,116.89 | 1,153.53 |
| Apple Container | 212.31 | 212.82 | 783.06 | 783.13 |

All 384 DOM launches passed. A two-descriptor file probe confirmed truncation to zero, preserved file offsets, partial truncation and zero-filled holes on regrowth at 8, 32 and 64 KiB on both Solo5 kernels and Apple. A separate probe retained a writable shared mapping across truncation and regrowth. Apple returned a zero at the previously written byte and reflected a subsequent mapped write through the descriptor. Both Solo5 kernels returned the old byte after regrowth and the descriptor did not see the subsequent mapped write. The candidate remains experimental. [VFS change](truncate-zero.patch) and [per-launch results](truncate-zero-launches.csv).

#### Which guest RAM remains resident?

An instrumented Solo5 host runner queried macOS `mincore` over the guest RAM mapping in 64 MiB bands at nine idle checkpoints. Two VMs completed all 64 shader-cache-disabled launches with the heap-growth guest. The lower 3 GiB of guest physical addresses covers the guest user-memory window. The upper bands cover the linked kernel, its heap and stack. Each cell below gives the two VM observations in MiB.

| Completed launches | Lower region resident | Upper region resident |
|---:|---:|---:|
| 0 | 0.22 / 0.22 | 57.98 / 57.98 |
| 1 | 427.73 / 427.17 | 103.77 / 102.55 |
| 48 | 551.73 / 543.14 | 341.91 / 342.80 |
| 64 | 570.11 / 575.17 | 425.70 / 431.16 |

A second pair of VMs enumerated the guest allocator's free ranges at exits 48 and 64. For each range, the host counted resident 16 KiB pages wholly inside it. At exit 64 the two VMs had 572.52 and 576.84 MiB resident in the lower region. Of that, 353.56 and 358.02 MiB lay wholly inside free ranges. Interiors from 256 KiB up to 4 MiB held 194.92 and 190.19 MiB resident. Interiors of at least 4 MiB held a further 143.59 and 153.56 MiB. Sub-page range edges are excluded. This locates host-backed pages that the guest considers available for reuse. These sums cover the guest RAM mapping, while whole-VM physical footprint also includes memory outside that mapping. [Per-band residency](guest-ram-residency.csv) and [free ranges grouped by size](allocator-free-residency.csv).

#### Returning free pages after the browser exits

A diagnostic guest cleared the host-page-aligned interiors of dirty free ranges at exits 48 and 64, skipping interiors smaller than 256 KiB. Its host runner lowered the minimum size for anonymous page replacement in the [zero-remapping experiment](../host-zero-remap.patch) from 4 MiB to 256 KiB. Both arms used this same runner and kernel. The control emitted the same checkpoints and skipped the clear. The host read its current and lifetime peak physical footprint synchronously before and after each pass.

| VM at exit 64, in run order | Footprint before (MiB) | Footprint after (MiB) | Lifetime peak through exit 64 (MiB) | Mean time, launches 49–64 (ms) |
|---|---:|---:|---:|---:|
| Control | 993.64 | 993.64 | 1,010.86 | 465.22 |
| Reclaim | 962.67 | 709.19 | 975.63 | 464.24 |
| Reclaim | 991.47 | 717.38 | 991.47 | 466.10 |
| Control | 968.41 | 968.41 | 971.86 | 463.78 |

The exit-64 passes returned 253.48 and 274.09 MiB to macOS in 5.75 and 6.92 ms. Maintenance ran outside the reported browser timings. Subsequent launches after the first pass reused memory, and the two arms' lifetime peaks overlapped. All 256 browser launches verified 42 and exited successfully. Runtime, fixed-address executable and PIE executable probes passed under ordinary and forced block extents. The earlier Apple idle measurement at exit 64 was 782.6 MiB. The later runs here used an experimental tender on every launch, and the cross-platform startup and lifetime-peak gap remains open. [Individual timings, reclamation and footprint readings](idle-reclaim.csv).

To reproduce the instrumentation, apply the [guest checkpoint](idle-reclaim-guest.patch) to the staged heap-growth kernel and the [driver change](idle-reclaim-driver.patch) to the repeated-launch driver. Run the driver with `reclaim` and `dom-no-shader-cache` in separate fresh guests. Both modes execute the same Chromium command. For host measurements, apply the [footprint reader](idle-footprint-tender.patch) alongside the zero-remapping patch with its minimum set to 256 KiB.

#### Page replacement during normal allocation versus idle reclamation

One instrumented host runner and one guest image ran all three Solo5 configurations. The guest requested the same clears at exits 48 and 64. The runner used anonymous page replacement for eligible zero fills of at least 256 KiB either throughout the run, only during those two idle passes, or never. Ordinary zero fills without replacement used the existing zero implementation. The second set reversed the platform order. All 512 JavaScript launches passed.

| Replacement policy | VM 1 / VM 2, mean launches 2–64 (ms) | VM 1 / VM 2, idle footprint at exit 64 (MiB) | VM 1 / VM 2, lifetime peak through exit 64 (MiB) |
|---|---:|---:|---:|
| All eligible fills | 416.83 / 431.55 | 729.38 / 721.81 | 970.78 / 975.64 |
| Idle passes only | 379.37 / 383.33 | 744.88 / 751.50 | 1,065.38 / 1,066.38 |
| Never | 381.51 / 386.70 | 1,147.96 / 1,164.96 | 1,147.96 / 1,164.96 |
| Apple Container | 204.17 / 206.46 | — | — |

With replacement enabled throughout, the two VMs performed 41,889 and 41,904 replacements outside maintenance, covering about 111 GiB cumulatively in each VM. The same physical addresses can appear repeatedly in that total. Restricting replacement to idle periods saved 37.46 and 48.22 ms per launch relative to continuous replacement. The lifetime peak increased by about 91–95 MiB relative to continuous replacement, but stayed 83–99 MiB below the unmodified zero-fill control. Apple memory was not sampled in this batch. [Launch times, host operation counts, maintenance costs and footprints](remap-window.csv).

#### Automatic discard after the init process reaps children

Build the experimental host and guest from the browser repository:

```sh
scripts/build-tender --idle-discard
python3 benchmarks/elf-ownership/build-experiment.py --best-fit --shared-lookup --shared-lifetime --collect-on-heap-growth --idle-discard
```

The host runner is `_build/elf-ownership/idle-discard/solo5-hvt`. The guest is `_build/elf-ownership/best-fit-shared-lookup-shared-lifetime-heap-growth-idle-discard.hvt`. The host advertises an experimental discard hypercall. Every sixteenth successful wait4 by the guest init process, the kernel offers aligned interiors of dirty free ranges of at least 256 KiB. The host can replace eligible pages within attached user memory and restores their guest permissions. A rejected request leaves the range available to the allocator. An older runner omits the feature bit and the guest skips the passes. For a matched control set `SOLO5_HVT_DISABLE_DISCARD=1` when starting the experimental runner.

Six VMs ran 64 JavaScript launches each with fresh retained profiles, one vCPU and 4 GiB configured. The driver uses ordinary wait4 and pauses at nine launch boundaries for the host memory sampler. Browser exec-to-exit time includes the parent's successful wait and its reclamation work. The initial runner also emitted diagnostic footprint messages; the host sampler measured all three platforms independently.

| Platform | VM 1 / VM 2, mean launches 2–64 (ms) | VM 1 / VM 2, idle footprint at exit 64 (MiB) | VM 1 / VM 2, lifetime peak through exit 64 (MiB) |
|---|---:|---:|---:|
| Solo5, automatic discard | 391.43 / 392.23 | 737.89 / 734.85 | 1,062.19 / 1,057.00 |
| Solo5, capability disabled | 392.17 / 389.44 | 1,151.05 / 1,161.75 | 1,151.05 / 1,161.75 |
| Apple Container | 213.48 / 210.88 | 782.33 / 783.11 | 782.33 / 783.11 |

All 384 launches completed. Four passes per enabled VM took 15.40 and 13.82 ms total. Every pass successfully returned free ranges. The byte counts reported by the guest are virtual range lengths and can include pages that already had no resident backing. The runtime, fixed-address executable and PIE executable probes passed with ordinary and forced block extents. The ordinary-mode probes also passed with the new guest on the shipping runner and the older heap-growth guest on the new runner. The build command reproduced the benchmark guest byte for byte. [Per-launch timings and host samples](native-idle-discard.csv).

A repeat used the runner built by the commands above, with footprint sampled externally and no host console instrumentation. At exit 64, enabled Solo5 guests measured 738.00 and 740.13 MiB idle, versus 1,166.16 and 1,177.60 MiB with the capability disabled and 782.58 and 782.55 MiB on Apple. Enabled Solo5 peaked at 1,054.86 and 1,066.67 MiB. Mean launches 2–64 took 385.00 and 391.33 ms enabled, 387.63 and 387.11 ms disabled, and 210.57 and 210.49 ms on Apple. All 384 launches passed. [Build confirmation and paired measurements](native-idle-discard-repeat.csv).

A six-VM comparison doubled the guest's minor heap from 16 to 32 MiB with automatic discard enabled on both Solo5 configurations. The larger nursery took 393.58 and 395.01 ms on mean launches 2–64 versus 390.88 and 390.21 ms for the 16 MiB controls. At exit 64 it used 768.69 and 752.53 MiB versus 734.96 and 737.47 MiB. The corresponding lifetime peaks were 1,042.44 and 1,063.71 MiB versus 1,061.97 and 1,058.77 MiB. Both Apple VMs took 210–213 ms with 782–783 MiB peak. All 384 launches passed. The default nursery remains 16 MiB. [Per-launch and checkpoint data](nursery-idle-discard.csv).

#### How startup changes as a guest ages

In four uninstrumented automatic-discard VMs from the two batches above, mean launch time rose from 353–359 ms on launches 2–9 to 416–430 ms on launches 57–64. Over the same windows Apple fell from 230–234 to 203–206 ms. Each launch created a fresh process and profile; the VM retained prior profiles.

Three additional automatic-discard guests recorded the arm64 virtual counter immediately before entering user mode and immediately after returning. Sampling was enabled around launches 2–9 and 57–64. The measured user-mode slices averaged 135–138 ms early and 137–140 ms late. The rest of the measured interval averaged 202–208 ms early and 275–284 ms late. Each interval outside user mode was assigned to its preceding exception, including scheduling, GC, callbacks and any time spent waiting. The measurement does not isolate syscall handler CPU time.

| Preceding arm64 syscall | Early visits per launch | Late visits per launch | Early interval sum (ms) | Late interval sum (ms) |
|---|---:|---:|---:|---:|
| epoll_pwait | 4,550 | 4,560 | 33.03 | 66.72 |
| wait4 | 22 | 22 | 0.74 | 10.46 |
| futex | 2,306 | 2,306 | 11.01 | 18.29 |
| munmap | 915 | 739 | 5.75 | 11.63 |
| mmap | 1,640 | 1,646 | 26.41 | 31.65 |

All 192 launches verified the JavaScript result and successful exit. The late window includes the automatic discard at exit 64 and can include a growth-triggered major collection. [Counters by VM and eight-launch window](late-trap-intervals.csv).

A checked single-pass best-fit selector combines adjacent free ranges as it scans them. The preceding selector built and reversed a temporary list of contiguous runs before choosing a placement. The new proof establishes the same chosen address for every range list, size and alignment, including ties. Select it with `--stream-fit` in place of `--best-fit` in the automatic-discard build command above.

With all other guest and host settings matched, the single-pass version averaged 395.83 and 391.57 ms on launches 2–64, versus 398.38 and 394.10 ms for the original selector. Its lifetime peaks were 1,055.89 and 1,044.96 MiB versus 1,061.71 and 1,059.63 MiB. Apple measured 212.90 and 213.11 ms at 782.25 and 782.42 MiB peak. All 384 launches passed. [Selector and equivalence proof](stream-fit.patch) and [timings and footprints](stream-fit-idle-discard.csv).

### Canceled timers across 64 launches

With idle discard enabled, applying the existing timer sweep reduced the VM lifetime peak from 1,054–1,056 MiB to 993–996 MiB. Apple Container peaked at 782 MiB. The trial rotated two VMs per configuration, each running 64 fresh Chromium profiles. Mean JavaScript launch time over launches 2–64 was 388–389 ms with the sweep, 392–393 ms on the control and 216–220 ms on Apple. After launch 64 the three idle footprints were 688–703, 733–734 and 782 MiB respectively. [Per-launch timings and footprints](late-sweep-idle-discard.csv)

The sweep left a substantial increase in launch time as the guest aged. Mean time from launches 2–9 to launches 57–64 rose from 358 to 417 ms with the sweep and from 359 to 424 ms on the control. In a separate four-VM run sampling guest program counters, the share in Kernel_process_calls rose from 1.1% to 6.8% in both configurations. On the control the allocator policy rose from 2.9% to 4.7%. Binary_heap accounted for only 19 of 8,962 late control samples. These samples locate executing code and do not measure time waiting or identify which data structure caused the extra work. [Program counter samples by symbol and VM](late-pc-samples.csv)

Two additional diagnostic guests counted entries in the process table immediately after each successful init wait. Both went from 7 entries after one Chromium invocation to 385 after 64. At the last observation 384 entries listed init as their parent, 382 had an exit status, and the table contained three live processes and four threads. Of the entries still present, 98 and 94 respectively were already marked reaped. No entry reported a missing parent. This gives a concrete input that grows for process-selection operations that scan the whole table. Counting entries alone cannot attribute the startup delay to a particular wait call. [Process census after each invocation](process-census.csv)

### Reaping adopted children between Chromium launches

The repeated-launch driver accepts `dom-reap-children` to collect exited children with nonblocking `waitpid(-1)` after Chromium exits. Both platforms used the same driver, fresh profiles and disabled shader disk caching. Timing includes collection. Eight VMs each completed 64 JavaScript launches, rotating control and cleanup order. Solo5 used the timer-sweep guest with automatic discard. This is a change to the behavior of the guest's launcher.

| Platform and launcher | Mean startup, launches 2–64 (ms) | Mean startup, last eight (ms) | Lifetime peak after 64 (MiB) |
|---|---:|---:|---:|
| Solo5 control | 381.7–384.3 | 409.2–412.1 | 1,007–1,015 |
| Solo5 with cleanup | 365.3–371.2 | 374.6–375.4 | 933–965 |
| Apple control | 210.6–213.3 | 201.4–203.9 | 782–783 |
| Apple with cleanup | 208.9–210.5 | 202.4–203.9 | 779 |

Each range covers two independent VMs. Solo5 collected 287–292 additional children and Apple collected 252–253. Cleanup also advanced Solo5's automatic discard counter because it counts successful init waits. Peak savings therefore include the change to discard frequency. One Solo5 cleanup VM was still at 965 MiB at the last checkpoint, while the other was at 674 MiB. [Individual launches and host footprints](reap-study.csv)

### Process table after a consuming namespace wait

The browser's namespace implementation of `waitid(P_ALL)` marked children reaped after publishing the exit status, but left the global PID entry in the process table. The Soma implementation now removes that entry on a consuming wait, after copying out the status. The existing namespace route accepts WEXITED and WEXITED with WNOHANG. A wait that finds a live child or no child never takes the removal path.

Both diagnostic VMs completed 64 Chromium launches. All 128 checkpoints contained zero entries marked reaped. Previously the last checkpoint had 94 or 98 such entries. The final table shrank from 385 entries to 285 and 291; the remaining 282 and 288 finished children had yet to be collected. The benchmark launcher waited for Chromium by PID and retained every profile. [Updated census](namespace-wait-census.csv) and [preceding census](process-census.csv)

In a separate four-launch check of the ordinary shipping kernel, both the old and updated versions completed launch one and failed launch two with a premature Chromium zygote exit in each of two VMs per version. Persistent measurements that reach 64 launches use the experimental ELF image lifetime and allocator changes described above.

With the timer sweep, ELF ownership, heap-growth collection and automatic discard enabled, removing the reaped entry reduced mean startup over launches 2–64 in both paired comparisons. The two updated VMs averaged 375.44 and 376.38 ms, compared with 383.37 and 383.20 ms on the old build and 213.75 and 212.19 ms on Apple. The last eight launches averaged 394–397 ms on the update and 407–418 ms on the old build. Peak footprint moved in opposite directions in the two pairs, from 1,005.53 to 1,008.00 MiB and from 1,013.69 to 995.49 MiB. Apple peaked at 782–783 MiB. Each VM verified 64 JavaScript launches using the original launcher. [Paired timings and footprints](paired-wait.csv)

### Allocation placement without ELF ownership

Two VMs using the shipping kernel and two with only its allocation function replaced by the checked single-pass best-fit policy all verified the first calculator launch and failed the second. In all four cases the guest reported insufficient memory for the ET_DYN image, Chromium lost its zygote and the driver exited 126. Two Apple VMs each verified all 16 requested launches. The browser processes and profiles were fresh on every launch. [Launch results including failures](placement-only-launches.csv)

In a separate set of fresh VMs, nine timing trials per case put headless startup at 383.2 ms on the shipping kernel, 380.4 ms with best fit and 334.8 ms on preloaded Apple. Headful verified frames took 461.8, 383.1 and 328.5 ms respectively. Median lifetime footprints over three separate trials were 568, 567 and 962 MiB headless and 622, 623 and 991 MiB headful. Changing placement alone left the repeated-launch failure reproducible. [Fresh-VM trials](placement-only-startup.csv)

### Two threads attempting failed execs

The failed-exec check also releases two threads at a barrier before each of eight pairs of exec attempts on the same process. Both threads check their stack values after each missing-interpreter failure. Apple Container returned ENOENT and Kykeon returned ENOEXEC. With each platform's observed errno, the Apple control, shipping guest and combined ownership guest all completed all 16 attempts. The thread-only controls passed on all three.

In two additional ownership VMs, a diagnostic inserted a 2 ms asynchronous delay at loader entry and counted in-flight loads by global PID. Both VMs observed two active loads for the same PID in all eight rounds. Both threads completed and the guest exited zero in each VM. This exercises overlapping failures before a successful image replacement. [Threaded probe](thread-failed-exec.c) and [guest test runner](check-failed-exec.py)

### Scanning ranges while preserving shipping placement

A second single-pass allocator preserves the shipping policy's choice of address. The Rocq proof equates it to the original fold for every range list, request size and alignment. In six instrumented JavaScript launches, cumulative managed allocation for the first 512 calls fell from 7.65–7.67 MB to 3.17–3.18 MB. Median cumulative time in the function fell from 0.896 to 0.475 ms. These figures measure allocation traffic and execution inside the instrumented function. [Source and proof](last-fit-scan.patch) and [allocator checkpoints](last-fit-scan-cost.csv)

In two independent fresh-VM batches, verified headful startup took 414.4 and 422.3 ms with the scan, compared with 372.5 and 399.6 ms on the control and 327.9 and 332.6 ms on preloaded Apple. The first headless comparison favored the scan by 4.5 ms. All 216 trials passed, with 15 timings and three separate peak measurements per platform, workload and batch. The shipping allocator retains its current implementation. [Browser startup and footprint trials](last-fit-scan-startup.csv)

The mixed-result probe releases two threads together. One tries an image with a missing interpreter, while the other replaces the process with a valid executable. In three trials each on Apple, the shipping guest, the combined ownership guest and the delayed-loader diagnostic, the replacement ran and the process exited zero. The diagnostic recorded overlapping loads in all three trials. The check covers this observed ordering and process exit. [Mixed-result probe](thread-replace.c)

### Looking up a child by PID during wait4

To reproduce the indexed 64-launch guest from the standard browser build, run:

```sh
scripts/build-tender --idle-discard
python3 benchmarks/elf-ownership/build-experiment.py --best-fit --shared-lookup --shared-lifetime --collect-on-heap-growth --idle-discard --indexed-wait --timer-sweep
```

For a comparison using only the wait change with the ordinary ELF loader, `scripts/build-kernel --indexed-wait` writes `_build/browser-indexed-wait.hvt`. Both switches are optional.

The separate `--direct-wait-plan` option builds Kykeon's checked readiness policy with a direct interpreter for wakeups. It can be combined with the persistent configuration above. With the warm-start measurement kernel, it saved 1.08–2.88 ms and reduced host instructions in six independent VM pairs. Fresh first-frame timing increased by a median 6.12 ms in 24 pairs with the default kernel. [Wait policy and proofs](direct-wait-plan.patch) · [Browser measurements](../../../kykeon/bench/browser-event-scans/README.md#interpreting-the-wait-policy-on-each-retry)


The wait policy can look up a positive PID directly on the initial check and when retrying a blocked wait. The resulting process still passes the original parent, PID and reaped-state checks. Selectors for any child, the current process group and a specific process group still scan the table. The guest probe checks a live sibling, a missing PID, a previously reaped PID, a running child with WNOHANG and process-group selection. It passed on Linux, the control and the updated guest with each child running its own executable. An earlier probe using nested forks without exec failed its child status assertion on both guest versions and passed on Linux.

In six persistent VMs, each running 64 verified Chromium launches, the original and updated images used the same ELF ownership, timer sweep, heap collection and automatic discard settings. The launcher only waited for Chromium by PID. Mean time over launches 2–64 fell from 376.32 to 357.24 ms in the first pair and from 377.88 to 357.51 ms in the second. The final eight launches averaged 361.46 and 359.12 ms, down from 396.94 and 403.46 ms. Fresh Apple Container averaged 211.51 and 211.17 ms over launches 2–64. Solo5 lifetime peaks varied from 993 to 1,001 MiB across both variants, while Apple peaked at 783 MiB. [Individual timings and host footprints](pid-select.csv)

With positive-PID lookup enabled, separately collecting adopted children lowered the lifetime peak in both pairs (1,001 to 984 MiB and 1,014 to 927 MiB). Mean startup increased from 362.34 to 368.42 ms and from 361.49 to 366.85 ms. Each VM used the same driver and completed 64 launches. Solo5's discard pass counts rose from four to 22 per VM. Apple with the same cleanup peaked at 778 MiB and averaged 219.77 and 209.60 ms. The series resumed at VM boundaries after the host ran short of disk space. Only completed VMs with all checkpoints are included. [Matched cleanup comparison](pid-cleanup.csv)

A separate cadence test kept the launcher and indexed guest fixed and changed how often the kernel submitted idle free ranges for host discard. Discarding on every successful init wait instead of every sixteenth reduced the two lifetime peaks from 991.25 and 986.53 MiB to 937.85 and 937.27 MiB. Mean launch time rose from 357.63 and 355.57 ms to 386.03 and 382.20 ms. Apple measured 210–211 ms and 782 MiB. The external sampler and all 384 verified launches used the same checkpoint schedule. [Per-launch timings and VM footprints](each-discard.csv)

On a fresh VM with the ordinary ELF loader, indexed waits took 395.40 ms headless versus 399.25 ms for the preceding kernel. Headful time increased from 386.70 to 452.80 ms. An independent headful repeat also favored the preceding kernel, 379.90 versus 435.70 ms. In a separate three-platform run the indexed kernel took 390.50 ms and 567.9 MiB headless and 582.80 ms and 658.7 MiB headful. Fresh Apple took 736.20 ms and 671.2 MiB, and 710.80 ms and 686.7 MiB respectively. Preloaded Apple took 329.65 ms and 961.5 MiB, and 326.70 ms and 989.8 MiB. All trials passed. These timings exclude boot and preloading. The normal build keeps the preceding wait policy. [Paired guest measurements](pid-paired-startup.csv), [headful repeat](pid-headful-repeat.csv) and [three-platform measurements](pid-platform-startup.csv)

When both builds discarded after every successful init wait, a prototype marked the successfully replaced aligned interior clean in the guest allocator. It retained dirty edge fragments and left rejected ranges alone. It reduced cumulative submitted lengths only from 87.1–87.3 GiB to 85.8 GiB across 64 launches. These lengths count repeated submissions of the same physical range. Mean startup rose from 382–385 ms to 397–403 ms. Lifetime peaks fell from 944–946 MiB to 930–941 MiB. Apple measured 211–212 ms and 783 MiB. A separate probe verified all bytes in twelve successive 16 MiB anonymous mappings, filled each with nonzero data, then exited the child. It passed with host discard enabled and disabled. The build retains its existing free-range accounting. [Prototype change](clean-discarded-interiors.patch) and [matched measurements](clean-interiors.csv).

The standard and indexed kernel build commands reproduced their measured binaries byte for byte, as did the persistent experimental build command above. The standard and indexed kernels both passed the guest runtime, PID selector, fixed-address exec and PIE exec probes.

### Loader work on repeated launches

The indexed-wait guest and Apple Container each ran three workloads in separate persistent VMs with one vCPU and 4 GiB. The same executable listed its library dependencies with `LD_TRACE_LOADED_OBJECTS=1`, printed its version, or calculated 42 with a fresh profile. The driver checked output and exit status. Each range below covers two independent VMs and gives mean guest time over launches 2–32. The second batch reversed the run order. All 384 launches passed.

| Workload | Solo5 (ms) | Apple (ms) |
|---|---:|---:|
| List dynamic dependencies | 5.64–6.49 | 0.81–0.85 |
| Print Chromium version | 9.58–9.64 | 7.28–7.41 |
| Render JavaScript and exit | 335.60–339.96 | 204.04–209.88 |

The full version invocation differed by about 2.3 ms per launch, while the browser workload differed by about 130 ms. The workloads execute different paths. Dependency listing includes writing the resolved library list and bypasses ordinary initialization, so subtracting it from the version time does not isolate relocation cost. [Individual launch timings](persistent-loader-stages.csv)

In a separate diagnostic, glibc printed the same relocation counts on both platforms. Four version launches per VM each produced one report of 1,115,486 relative relocations. Four complete JavaScript launches produced sixteen reports of that size and eight reports of 3,707 relative relocations in each VM. Each platform repeated the series twice. These are counts from the dynamic linker, not elapsed times. [Relocation reports](persistent-loader-relocations.csv)

Forcing eager symbol binding with `LD_BIND_NOW=1` increased Solo5 mean startup over launches 2–16 from 340.02 to 344.34 ms and from 339.80 to 343.48 ms. The respective lifetime peaks rose from 796.10 to 801.99 MiB and from 780.80 to 795.05 MiB. Apple went from 215.19 to 220.78 ms and from 216.55 to 216.78 ms, with all four peaks between 704 and 705 MiB. All 128 JavaScript launches passed. [Eager and default symbol-binding trials](eager-symbol-binding.csv)

In a separate experiment, the namespace child lookup read the parent's global PID once before scanning the process table. Each VM completed 64 verified JavaScript launches. Mean time over launches 2–64 was essentially unchanged in both pairs (357.93 to 358.48 ms and 358.06 to 357.96 ms). Solo5 peak footprint fell from 1,008 to 992 MiB and from 1,004 to 986 MiB. Apple averaged 208–209 ms and peaked at 782–783 MiB. The benchmark retains the change as an experiment. [Soma change](local-child.patch) and [individual measurements](local-child.csv)

### Allocation in the data syscall handler

The Soma handler now classifies each syscall before constructing its limit, mapping or clone callbacks. Three instrumented fresh browser VMs per build measured the path from handler entry to delegation for two unrelated syscalls. At 3,072 gettid calls and 4,352 epoll_pwait calls per VM, the old path allocated 888 managed bytes per call and the new path allocated 344. Both counts include the same measuring wrapper. [Cumulative allocation and timing counters](data-routing-counters.csv)

In 90 separate fresh VMs, the old and new headless medians were 386.85 and 387.40 ms. Headful medians were 377.80 and 377.65 ms. Peak footprints were 569.5 and 568.9 MiB headless, and 651.9 and 623.1 MiB headful. Preloaded Apple measured 340.25 ms and 961.3 MiB headless, and 333.95 ms and 988.9 MiB headful. Each workload had 12 timing trials and three separate lifetime peak measurements per platform. The CSV uses solo for the control, fit for the new handler and warm for preloaded Apple. [Fresh VM trials](lazy-data-paired-startup.csv)

Two long-lived VMs per variant launched the calculator 64 times each with the experimental indexed-wait guest. Mean startup over launches 2–64 shifted from 357.91 to 357.50 ms and from 355.95 to 355.77 ms. The corresponding host VM lifetime peaks fell from 991.56 to 978.91 MiB and from 987.50 to 980.46 MiB. Apple averaged 210.96 and 208.58 ms, with peaks of 781.99 and 781.75 MiB. The allocation reduction is repeatable at the syscall level. The whole-browser measurements show little difference in elapsed time. [Per-launch times and VM footprints](lazy-data.csv)

Redirecting Chromium's stderr to a separate guest file on every launch made little difference to elapsed time. Two indexed Solo5 VMs wrote 100,410 bytes each across 16 launches and averaged 340.29 and 338.95 ms over launches 2–16. Console controls averaged 340.86 and 340.39 ms. The file-writing guests peaked at 775–779 MiB, compared with 796–804 MiB for the console controls. Apple wrote 73,934 bytes in each file-writing guest and averaged 214–216 ms with either destination. Each variant retained diagnostic output and verified 42 and successful exit. [Individual launch timings, stderr sizes and lifetime peaks](stderr-output.csv)

### Namespace scans during process exit

Two instrumented indexed guests each completed 64 JavaScript launches. The search for a namespace's init process ran twice per launch and averaged 51 microseconds in total per launch. The reparenting scan averaged another 5 microseconds and the namespace init exit scans averaged 105 microseconds. The table grew from 7 to as many as 304 entries. Even over the final eight launches per VM, the three operations together averaged 0.30 ms per launch. Timing surrounded each synchronous table traversal, with diagnostic output written afterward. [Scan counts, table sizes and elapsed time](namespace-exit-scans.csv)

### A smaller OCaml minor heap

Reducing the indexed guest's OCaml minor heap from 16 to 4 MiB shortened mean JavaScript startup over launches 2–64 from 356.79 to 353.92 ms and from 358.61 to 350.96 ms. Peak VM footprint increased from 986.83 to 996.72 MiB and from 993.17 to 999.22 MiB. The smaller minor heap improved elapsed time at a cost in measured peak footprint. The shipping setting remains 16 MiB. Each configuration ran 64 verified launches in two VMs. Apple averaged 208.9 ms and peaked at 782 MiB. [Individual measurements](small-nursery.csv)

### Returning the namespace thread ID

The browser entry handler now answers gettid for a namespace member using the existing local thread-ID lookup. Other threads reach the existing fallback. Three checked properties cover the original membership decision, descriptor independence, and the namespace's local-TID operation. The runtime probe also exercised nested PID namespaces and a worker thread with a TID distinct from its namespace leader.

A static arm64 probe checked the result of every gettid call, first as the initial program and then as PID 1 in a new user and PID namespace. Over 65,536 calls in each scope and three fresh VMs per build, the median cost per call fell from 803 to 693 ns in the initial program and from 854 to 559 ns in the namespace. Apple took 118 ns in both. [Probe source](gettid.c) and [raw elapsed times](gettid-cost.csv)

In 90 fresh VMs the verified headless medians were 381.60 ms on the control, 381.65 ms on the updated guest and 320.55 ms on preloaded Apple. Headful medians were 417.40, 382.65 and 318.90 ms. Individual Solo5 frame times ranged from 352 to 577 ms, so the headful difference needs replication. Host VM lifetime peaks were 568.7, 569.5 and 962.1 MiB headless, and 656.0, 661.3 and 990.5 MiB headful. [Fresh-VM timings and footprints](gettid-startup.csv)

On the indexed experimental kernel, mean time for launches 2–64 shifted from 359.33 to 360.91 ms in one pair and from 356.75 to 354.88 ms in the other. The respective lifetime peaks changed from 981.77 to 989.17 MiB and from 997.71 to 959.60 MiB. Apple averaged 209–210 ms and peaked at 782–783 MiB. All 384 Chromium launches verified 42 and a successful exit. [Per-launch timings and footprints](tid-direct.csv)

### Scheduler deadline across 16 launches

The scheduler checks for a waiting callback every 32 traps and can yield after 250 microseconds. Changing only the deadline to 125 or 500 microseconds produced mixed results across two persistent VMs per configuration. Each VM launched a fresh Chromium process and profile 16 times, verified 42 and checked the exit status. The second round reversed the four-platform order. Times below are the mean of launches 2–16 in each VM. Memory is the macOS lifetime peak physical footprint of the VM process.

| Deadline | Round 1 (ms / MiB) | Round 2 (ms / MiB) |
|---|---:|---:|
| Solo5, 125 µs | 339.69 / 792.66 | 339.81 / 796.58 |
| Solo5, 250 µs | 342.58 / 794.47 | 337.90 / 785.49 |
| Solo5, 500 µs | 341.16 / 789.22 | 340.13 / 790.80 |
| Apple Container | 217.57 / 704.60 | 213.56 / 704.64 |

The indexed guest retains the 250 µs setting. [Individual launches](scheduler-deadline.csv)

### Executing adjacent guest trap actions together

The first prototype checked pending signals, delivered a pending signal when present, entered the guest and read the exception register in a single scheduler interpreter step. It reused the existing exception decoder. Soma verified the action order and the four guest runtime and executable probes passed. Three VMs per configuration checked every result in 65,536 gettid calls in each of two scopes. The median initial-namespace cost fell from 693 to 682 ns and the nested-namespace cost fell from 554 to 542 ns. Apple measured 118 ns in each. [Soma change](trap-entry.patch) and [syscall measurements](trap-entry-gettid.csv)

Across 90 fresh VMs, median headless startup went from 378.90 to 380.75 ms and headful startup from 425.50 to 407.15 ms. Preloaded Apple took 319.70 and 321.70 ms. Solo5 lifetime peaks changed from 569.0 to 567.3 MiB headless and from 625.0 to 620.6 MiB headful. In a separate 64-launch comparison, the updated kernel averaged 358.45 and 357.43 ms over launches 2–64. The corresponding controls took 360.21 and 354.58 ms. Lifetime peaks changed in opposite directions across the pairs. Apple measured about 209 ms and 782 MiB. [Fresh-VM trials](trap-entry-startup.csv) and [repeated-launch trials](schedule-fuse.csv)

A second prototype also ran the syscall counter increment, register reads, existing exception handler and promise-state read in the same scheduler step. Both patches apply in order to the staged Soma scheduler. All four runtime probes passed. The median gettid cost across three VMs fell from 693 to 644 ns in the initial namespace and from 558 to 496 ns in the nested namespace. Apple measured 118 ns in each scope. [Incremental Soma change](trap-syscall.patch) and [syscall timings](trap-syscall-gettid.csv)

Against the shipping guest in 90 fresh VMs, headless time was effectively unchanged (381.55 versus 381.45 ms) and the verified frame time was 385.50 versus 419.75 ms. Headful measurements ranged from 343 to 573 ms across the two Solo5 builds. The respective lifetime peaks for the updated guest and control were 568.8 and 569.3 MiB headless, and 628.2 and 615.4 MiB headful. Preloaded Apple measured 321.00 ms and 962.0 MiB headless and 320.80 ms and 990.7 MiB headful. The additional steps also ran against the first prototype in two persistent VM pairs. Mean startup over launches 2–64 went from 358.70 to 358.91 ms and from 356.54 to 353.47 ms. Peak footprints rose by 5 and 7 MiB. Apple averaged 210 ms and peaked at 783 MiB. Both scheduler prototypes remain experimental. [Fresh-VM trials](trap-syscall-startup.csv) and [repeated-launch trials](syscall-batch.csv)

### Zeroing free host pages after removing the guest mapping

Both HVF runners removed the guest mapping for each validated idle free range and restored the original permissions afterward. The control replaced its backing with a new anonymous mapping. The candidate issued macOS MADV_ZERO while the guest mapping was absent. A reuse probe ran 33 child processes on each runner, checked every byte in each new 16 MiB mapping before dirtying it, and passed across two discard cycles.

Two VMs per runner then completed 64 verified calculator launches. Their four discard passes per VM took a total of 25.38 and 25.09 ms with MADV_ZERO versus 14.10 and 14.65 ms with anonymous replacement. At exit 64, MADV_ZERO used 764 and 760 MiB idle, compared with 688 and 680 MiB on the control. Candidate lifetime peaks were 1,046 and 1,038 MiB versus 1,018 and 998 MiB. Mean startup over launches 2–64 was 354–355 ms on the candidate, 354–356 ms on the control and 208–210 ms on Apple. Apple peaked at 783 MiB. The experimental idle-discard runner retains anonymous replacement. [Host change](zero-advice.patch), [per-pass measurements](zero-advice-passes.csv) and [individual launches and footprints](zero-advice.csv)

A residency experiment let the host decline an idle discard if fewer than one in sixteen host pages in the range were resident. The guest retained its dirty-range accounting after a decline. In two VMs, each running 64 verified launches, the host declined 13 ranges totaling 3.70 GiB per VM across four maintenance passes. The cumulative volume successfully remapped dropped from 5.45–5.47 GiB to 1.75–1.76 GiB. Checking residency raised total maintenance time from 14 to 95–98 ms. Exit-64 idle footprints rose from 680–682 to 741–746 MiB. Mean startup and lifetime peak moved in opposite directions across the two pairs. Both runners passed the 33-child dirty-memory reuse probe. [Host change](resident-discard.patch), [maintenance counters](resident-discard-passes.csv) and [individual launches](resident-discard.csv)

### Managed heap retained by exited process table entries

Two diagnostic guests ran the unchanged calculator workload with 64 fresh profiles. After the last successful wait, the global process table contained 281 or 288 exited processes and three live processes. Each VM measured managed live words after two full major collections, repeated the collections for a control reading, then removed only the exited table entries and collected twice more. The two pre-removal readings matched exactly in each VM. Removing the entries freed 2.51 and 2.50 MiB of managed heap. The experiment changed the process table only at the final checkpoint of these disposable VMs. This measures the additional heap held through that table at exit 64. Host physical footprint, earlier peaks and resources held independently of the table have different accounting. [Heap counts](exited-process-heap.csv)

### Zero-timeout epoll waits by registration count

A static arm64 program registered 1, 8, 32 or 64 eventfds. At each width it checked 1,024 zero-timeout waits with no ready descriptors, then another 1,024 with one level-triggered eventfd readable throughout. Each positive result had to return exactly EPOLLIN and the expected registration's data. Each VM ran the series in the initial namespace and again as PID 1 in a new user and PID namespace. Three fresh VMs per platform ran the same executable.

Inside the nested namespace, median time per empty wait rose from 1.56 µs at one registration to 12.05 µs at 64 registrations on shipping Solo5. Apple measured 0.16 and 0.13 µs. With one descriptor ready, the corresponding Solo5 times were 2.17 and 12.67 µs, and Apple took 0.19 and 0.16 µs. The guest filters registrations and scans for readiness even when no descriptors are ready. This eventfd workload isolates scaling with registrations. Chromium also uses other descriptor types. [Probe source](epoll-width.c) and [measurements at every width](epoll-width.csv)

A cheaper check sampled up to nine evenly spaced runs of eight host pages in free ranges of 32 MiB or larger. It would decline a discard only when every sample was nonresident. Across two 64-launch VMs it declined zero of 804 and zero of 781 requests. Four maintenance passes took 14.6 ms per VM, comparable to the 14.4–14.7 ms controls. The candidate measured 2.5–3.9 ms faster per launch with 8–19 MiB lower peaks, but the policy remapped every range it checked. These differences therefore do not establish a benefit from skipping remaps. [Sampled check](sparse-discard.patch), [maintenance counts](sparse-discard-passes.csv) and [all trials](sparse-discard.csv)

Two separately instrumented indexed VMs counted every registration visited during Chromium's readiness scans. Across launches 2–16, the VMs averaged 50,288 and 50,958 visits per launch, in 12,831 and 13,050 scans respectively. Unix socketpairs accounted for 74.48% and 74.39% of visits. Eventfds accounted for the rest. The largest table had 16 registrations. The histogram includes asynchronous scans performed after a wakeup, so it can include several scans per epoll wait. [Per-launch table-width and descriptor histograms](chromium-epoll-watches.csv)

The browser kernel now evaluates the common readiness masks directly in Soma. The direct paths use the existing poll-state and event-mask policies and preserve the order of live field reads. Other kinds continue through the readiness interpreter. Checked properties cover the eventfd count and the order of socketpair queue reads. The guest runtime checks passed, including edge-triggered and one-shot rearming. All eleven additional pipe, socketpair, timerfd and nested epoll observations returned identical masks on both guest versions and Linux. [Soma change](../../soma/direct-ready.patch) and [returned masks](direct-ready-cases.csv)

At eight registrations in a nested PID namespace, the median empty eventfd wait fell from 2.85 to 2.61 µs. An empty Unix socketpair wait fell from 2.93 to 2.79 µs. With one readable socketpair, it fell from 3.70 to 3.50 µs. Apple took 0.14 µs empty and 0.16 µs ready for socketpairs. Each platform used the same arm64 probe, which accepts the argument `socketpair` for the second workload. The guest still scans the table. [Eventfds](epoll-direct.csv) and [Unix socketpairs](socketpair-width.csv)

Two independent batches of 90 fresh VMs compared the shipping control, updated guest and preloaded Apple. Each batch used twelve timings and three separately measured host VM lifetime peaks per workload and platform. The second batch swapped the order of the guest variants. Headless startup fell from 379.75 to 378.15 ms and from 377.00 to 374.75 ms. Headful startup fell from 401.15 to 376.35 ms and from 414.10 to 372.00 ms. Individual Solo5 frame times ranged from 342 to 578 ms. Headful peak fell from 644.5 to 613.4 MiB and from 643.8 to 621.6 MiB. Preloaded Apple took 323.85 and 323.95 ms headful at about 991 MiB. [First batch](direct-ready-startup.csv) and [repeat](direct-ready-repeat.csv)

In the persistent indexed guest, the updated kernel averaged 360.19 and 355.47 ms over launches 2–64. The corresponding controls took 359.90 and 357.11 ms. The updated guest peaked at 986.36 and 985.10 MiB versus 985.06 and 975.50 MiB for the controls. Apple took 210.69 and 208.47 ms at 782.28 and 782.49 MiB. All 384 launches computed 42 and exited successfully. [Individual launches and host footprints](mask-ready.csv)

### glibc pthread stack caching across Chromium launches

The direct-readiness experimental guest and Apple Container each launched Chromium 16 times per VM using the existing repeated-launch probe, a new profile per launch, shader disk caching disabled, one vCPU and 4 GiB. Each launch required a calculator result of 42 and a successful browser exit. The guest rested briefly at the existing probe checkpoints outside the launch timer. The two runs reversed platform and configuration order. Apple started with a fresh guest cache. Solo5 used the idle-discard runner. Each row gives a VM's mean time over launches 2–16 and its lifetime peak host footprint.

| Platform and setting | First VM (ms / MiB) | Second VM (ms / MiB) |
|---|---:|---:|
| Solo5 default | 331.47 / 799.94 | 328.57 / 802.81 |
| Solo5, pthread stack cache disabled | 329.36 / 793.81 | 331.18 / 807.49 |
| Apple default | 219.65 / 704.61 | 213.53 / 705.19 |
| Apple, pthread stack cache disabled | 212.80 / 705.17 | 212.92 / 705.05 |

Setting `GLIBC_TUNABLES=glibc.pthread.stack_cache_size=0` moved Solo5 time and memory in opposite directions across repeats. It did not consistently recover either resource on this workload. All 128 launches passed. [Individual launch times and VM peaks](pthread-stack-cache.csv)

### Routing unrelated calls past the Unix socket handlers

A Soma prototype forwards syscall numbers below 57 and from 67 through 197 directly to the existing kernel handler once they have passed namespace dispatch and argument validation. The packet and pathname socket handlers delegate every syscall in these ranges. The four runtime and executable probes passed. [Prototype change](inner-socket-routing.patch) and [direct clock syscall measurements](inner-socket-clock.csv).

On the shipping guest, median headless startup changed from 366.40 to 364.20 ms and verified frame time from 365.50 to 387.70 ms. Preloaded Apple measured 321.80 and 314.60 ms. Peak VM footprints for the control and candidate were 568.6 and 567.9 MiB headless and 629.6 and 624.6 MiB headful. All 72 launches passed, with nine timings and three separate peak measurements per cell. [Fresh-VM trials](../inner-socket-routing.csv)

On the persistent experimental guest, the mean over launches 2–16 changed from 343.08 to 337.87 ms in the first pair and 340.05 to 338.62 ms in the second. Candidate peaks were 801.80 and 796.63 MiB versus 789.08 and 792.52 MiB for their controls. Apple averaged 218.02 and 217.34 ms at 705.41 and 704.91 MiB. Each of the 96 launches verified the calculator output and exit. The mixed startup and footprint results do not justify adding the extra routing condition to the release. [Repeated-launch trials](inner-socket-persistent.csv)

### Namespace dispatch for realtime and monotonic clock reads

The second prototype forwards arm64 clock_gettime and gettimeofday through the existing fallback at the namespace entry point. Its Soma checks cover initial-namespace routing, unconditional delegation and the corresponding member route. The four runtime and executable probes passed using the offline tender attachment. A dedicated probe timed 32,768 direct syscalls per clock in each of the initial and nested user/PID namespaces, in three fresh VMs per platform. The nested monotonic/realtime/gettimeofday medians were 1,210/2,091/2,096 ns on the release, 951/1,780/1,795 ns with direct dispatch and 137/136/128 ns on Apple. These timings apply to direct kernel entries. [Soma prototype and checks](direct-clock-routing.patch) and [individual syscall measurements](direct-clock-syscalls.csv).

Across 72 fresh-VM trials, the standard headless medians were 375.0 ms on the release, 376.7 ms on the prototype and 320.1 ms on preloaded Apple. Headful medians were 384.9, 373.8 and 321.2 ms respectively. A separate 60-launch Solo5 comparison used the same pipe observer on both kernels. Across twelve timings per case the blank DOM arrived in 346.42 ms on the release and 345.51 ms with direct dispatch. The calculator DOM arrived in 353.88 and 353.97 ms, with median lifetime peaks of 570.3 MiB on both in three separate measurements. The direct syscall improvement did not translate into a consistent browser startup improvement. [Platform comparison](direct-clock-startup.csv) and [DOM delivery and shutdown](direct-clock-output.csv).

### Small getrandom requests during headless startup

A traced calculator launch on the shipping guest made 1,433 successful getrandom calls. Of these, 895 requested 32 bytes and 460 requested eight. A static arm64 probe issued 8,192 requests per size in each of four fresh VMs per platform. For 32 bytes, the median was 1,143 ns per call on Solo5 and 187 ns on Apple Container. A candidate used the existing Solo5 host CSPRNG primitive for requests of 1–256 bytes and retained the guest generator for other sizes or a failed host request. It took 1,823 ns per 32-byte call. The candidate made a fresh request for each call and kept the guest-buffer copy unchanged.

Weighting the per-size medians by the traced size mix gives 1.62 ms on the release, 2.58 ms on the candidate and 0.28 ms on Apple. These are estimates using a single-threaded probe with zero flags, not timings of the calls inside Chromium. The measured size mix included 103 calls with nonzero flags. The shipping guest keeps its existing generator. [Browser request counts](getrandom-browser.csv), [probe source](getrandom-cost.c), [per-VM measurements](getrandom-cost.csv) and [diagnostic change to the staged kernel](getrandom-host.patch).

### Futex wakeups and thread handoffs

A headless calculator trace recorded 1,532 private FUTEX_WAKE calls. Of those, 768 woke one waiter and 764 returned zero. A two-thread probe alternated an atomic turn word for 8,192 handoffs per VM and separately measured 4,096 empty wakes. The handoff timer includes creating and joining the peer. Both platforms verified the final turn. A successful wait can occur a different number of times on each scheduler even with identical application work.

Over four fresh VMs per case, the release took 1,198 ns per empty wake and 2,505 ns per handoff. Apple took 135 and 393 ns. An experimental Soma syscall wrapper paused the calling Lwt thread only after a successful private wake. This reduced successful waits from 8,191 to 4,096, but increased time per handoff to 10,031 ns. A separate trace showed 4,103 HVT polls with this change versus seven on the release. All requested zero wait time. With the original runner the median time spent inside the host poll handler went from about 0.1 ms per VM to about 60 ms. [Probe](futex-handoff.c), [per-VM measurements](futex-handoff.csv) and [guest patch](futex-wake-yield.patch).

With the original macOS runner, the extra yield also increased browser startup. The headless medians were 360.95 ms on the release, 437.70 ms with the yield and 318.45 ms on preloaded Apple. The headful medians were 353.70, 496.55 and 315.10 ms. All 54 fresh-VM launches and four guest runtime probes passed. [Browser trials](futex-wake-startup.csv).

### Immediate kqueue polling in the macOS Solo5 runner

Solo5 runner commit `692d536` uses Darwin's kevent64 immediate flag when the guest asks for a zero-timeout poll. Positive timeouts still use the guest's requested interval. A host regression test exercised both readable descriptors, a high-numbered handle, an empty timed wait and a delayed write. The Solo5 guest time test passed five one-second sleeps. The shipping readiness guest passed four runtime probes and all eight Linux/Solo5 headless and headful rendering cases.

In three VM traces of the yielding futex probe, all 4,103 host polls requested zero timeout. The median cost inside the poll handler fell from 14.88 µs to 0.18 µs per call. Aggregate handler time fell from 61.07 to 0.74 ms. With the release guest the same probe issued only seven polls. In four uninstrumented VMs per configuration, handoff time with the yielding guest fell from 10,045 to 2,544 ns. With the unchanged guest it moved from 2,478 to 2,465 ns. [Host poll counts and timing](hvt-immediate-polls.csv) and [guest handoff measurements](futex-hvt-poll.csv).

A direct runner comparison held the shipping guest image fixed. Headless startup changed from 362.80 to 362.10 ms and verified frame time from 381.10 to 380.20 ms. Respective lifetime peak footprints moved from 567.2 to 568.1 MiB and from 624.6 to 615.5 MiB. Nine timing and three separate peak measurements per cell all passed. In two persistent guest pairs, switching only the idle-discard runner changed mean startup over launches 2–16 from 326.71 to 323.14 ms and from 327.46 to 323.77 ms. The previous/immediate peaks were 790.06/791.19 and 792.27/779.92 MiB. Fresh Apple VMs averaged 211.36 and 216.43 ms over repeated launches and peaked at about 705 MiB. [Fresh VM comparison](hvt-immediate-browser.csv) and [persistent guest comparison](hvt-immediate-persistent.csv).

Retesting the experimental wake policy on the immediate runner still favored the shipping guest. Headless medians were 363.80 ms on the release and 419.25 ms with explicit yields, and headful medians were 385.35 and 499.25 ms. The default guest retains its existing wake policy. [Wake policy retest](hvt-immediate-wake.csv).

### Does Chromium commit its entire thread stack at startup?

The guest trace included 97 reservations of 8 MiB plus a 64 KiB guard. A [static probe](stack-mappings.c) reserved 32 stacks at a time, enabled read/write access to the usable range and touched four 4 KiB pages per stack. Across four VMs per platform and size, the median cost on Solo5 to reserve, protect, touch and unmap an 8 MiB stack was 2.96, 3.98, 6.76 and 6.66 µs per stack. On Apple Container these operations took 0.25, 0.61, 3.17 and 1.63 µs. [Measurements in nanoseconds per 128 stacks](stack-mappings-time.csv).

In separate VMs the median host footprint increase after touching 32 stacks was 5.06 MiB with 512 KiB stacks and 5.25 MiB with 8 MiB stacks on Solo5. Apple Container increased by 0.16 and 0.19 MiB respectively. The zero-stack control underwent the same observation delays. These measurements include the guest runtime and show that reserving larger stacks did little to increase physical footprint at this stage. [Footprint at each checkpoint](stack-mappings-memory.csv).

Timing just the syscall handler for the matching mmap, mprotect and munmap signatures during four headless launches gave 0.68–0.70 ms total per launch and approximately 5 MiB of cumulative managed allocations. Four headful launches spent 0.50–0.84 ms in those handlers. The measurement excludes subsequent page faults and thread creation. [Handler totals by launch and syscall](stack-mappings-browser.csv).

### Readiness sampling during startup

OCaml Memprof sampled guest managed allocations between command execution and exit at one sample per 20,000 allocated words. The three headless runs produced 7,741–7,829 samples. The most frequent top frame, kernel_events.sample, accounted for about 3% of samples in each. The headful command included capture and teardown, with greater variability. [Sampled words by launch and top frame](browser-allocation-samples.csv).

An [experimental Soma change](readiness-sample-direct.patch) evaluated the registration mask, object and readiness directly. All 72 browser trials passed. Across nine timing runs per cell, headless startup went from 360.6 to 362.1 ms and headful startup from 351.4 to 352.8 ms. Across three separate footprint runs per cell, headless peak went from 568.8 to 567.5 MiB and headful peak from 645.9 to 655.5 MiB. The shipping implementation was retained. [Per-VM results](readiness-sample-startup.csv).

A separate release confirmation rotated Solo5, fresh Apple Container and preloaded Apple Container across 90 successful launches on the M4 Pro. Each cell reports the median of 12 guest workload timings and three separate host VM lifetime peak footprint measurements. All VMs had one vCPU and 4 GiB configured. Apple preloading read the dependency files before the timer started. Timing starts inside the VM and excludes VM boot. [Individual measurements](stack-release-confirmation.csv).

| Workload | Solo5 | Fresh Apple Container | Preloaded Apple Container |
| --- | ---: | ---: | ---: |
| Headless JavaScript DOM | 364.35 ms / 568.8 MiB | 724.25 ms / 671.4 MiB | 317.85 ms / 961.4 MiB |
| Headful verified frame | 345.45 ms / 614.2 MiB | 690.55 ms / 686.3 MiB | 316.25 ms / 990.0 MiB |

### When a repeated launch delivers the calculated DOM

A [pipe-based driver](dom-arrival.c) timestamped the first read containing the calculated output and then waited for successful Chromium exit. Each of eight persistent VMs launched 16 browsers. Both VM types had one vCPU and 4 GiB. Each range below spans the means over launches 2–16 from two independent VMs. The profile-reuse cases still started a new browser process each time. [All launch timings](persistent-dom-arrival.csv).

| Platform and profile | Launch to calculated DOM | DOM to process exit |
| --- | ---: | ---: |
| Solo5, new profile | 296.4–300.8 ms | 17.9–18.2 ms |
| Apple, new profile | 164.1–164.6 ms | 35.6–37.0 ms |
| Solo5, reused profile | 282.6–286.2 ms | 17.8–18.7 ms |
| Apple, reused profile | 144.2–144.6 ms | 34.5–35.3 ms |

With fresh profiles, the elapsed time difference before DOM delivery was 132–137 ms across paired VMs. Solo5 reclaimed about 17–19 ms of that difference before process exit.

The [navigation-clock variant](dom-arrival-clock.patch) wrote a calculator fixture under /tmp and obtained its navigation time origin from the DOM. On the original runner, most of the extra time occurred before navigation. Adding [first-run switches](dom-arrival-first-run.patch) to this variant yielded differences of at most 1.5 ms in the per-VM means to calculated DOM across the paired Solo5 trials. Two further controls used identical fixture bytes across archive and tmp paths, and independently compared creating one file before the first launch with skipping that step. Neither control accounted for the large change in Solo5 measurements between driver builds. [Navigation trials](dom-arrival-clock.csv), [first-run trials](dom-arrival-first-run.csv), [fixture-path probe](dom-arrival-path.patch) and [trials](dom-arrival-path.csv), [parent file-creation probe](dom-arrival-parent.patch) and [trials](dom-arrival-parent.csv).

### Partial host pages in immutable root disks

Changing only the length of a disk image reproduced the difference. Appending 20 KiB of zeros after the tar end marker left the guest files identical but moved the disk end 4 KiB beyond a 16 KiB macOS page boundary. With the old macOS runner, repeated launch to calculated DOM increased from 313.8 and 320.3 ms to 396.7 and 400.1 ms in two pairs of VMs. Padding that same original archive to the next 2 MiB boundary gave 330.5 and 322.7 ms. [All disk-length control trials](block-view-volume.csv).

Solo5 runner commit `a6146fb` rounds only the host mapping length. The guest-visible disk capacity and bounds on block reads stay exact. A guest regression test checked the final byte, padding, out-of-range reads and read-only writes in whole-device and forced-extent modes. The previous runner failed the test. The release calculator and screenshot images already end on host page boundaries.

On the affected disk, successive Chromium processes in the same VM delivered the calculated DOM in 321.2 and 318.2 ms with the fix, versus 413.9 and 400.1 ms with the previous runner. Peak footprint fell from 1,330.2 and 1,358.2 MiB to 788.2 and 794.8 MiB. Apple Container reached the DOM in 170.4 and 174.7 ms with peaks of 702.3 and 702.0 MiB. Times are VM means over launches 2–16. Each of the 96 launches verified 42 and successful exit. [Individual launches and VM footprints](block-view-fixed.csv).

For the fresh-VM comparison, appending one 4 KiB sector to each release archive reproduced the partial-page case without changing either workload. The median of nine workload timings and three separate lifetime peak footprint runs per cell follows. [All 72 launches](block-view-launch.csv).

| Workload | Previous Solo5 | Updated Solo5 | Preloaded Apple |
| --- | ---: | ---: | ---: |
| Calculated DOM | 483.90 ms / 896.7 MiB | 376.80 ms / 568.7 MiB | 342.50 ms / 962.0 MiB |
| Verified frame | 444.30 ms / 953.6 MiB | 358.50 ms / 624.4 MiB | 334.50 ms / 991.0 MiB |

On the already-aligned release disks, a separate run compared the updated Solo5 runner with fresh and preloaded Apple Container. Each cell gives the median of 12 workload timings and three separate VM lifetime peak footprint runs. All 90 launches passed on the M4 Pro with one vCPU and 4 GiB configured. Timings exclude VM boot and, for preloaded Apple, file preloading. [Individual measurements](block-view-confirm.csv).

| Workload | Updated Solo5 | Fresh Apple | Preloaded Apple |
| --- | ---: | ---: | ---: |
| Calculated DOM | 375.85 ms / 566.5 MiB | 755.95 ms / 671.5 MiB | 325.90 ms / 962.0 MiB |
| Verified frame | 394.75 ms / 629.5 MiB | 750.05 ms / 685.8 MiB | 327.35 ms / 989.5 MiB |

The updated shipping runner also passed all eight Linux/Solo5 rendering compatibility cases across headless and headful modes and both viewport settings.

### Guest physical placement of the immutable disk

Appending zeros after the tar end marker placed the archive at three guest physical offsets modulo 2 MiB. The release starts at offset 0x130000, the aligned variant at zero, and the half variant at 1 MiB. The Chromium file starts 4 KiB into all three archives. A balanced order rotated these variants and preloaded Apple across 12 workload timings and four independent footprint trials per cell. All 128 launches passed. [Time and footprint measurements](disk-view-placement.csv).

| Placement | Headless DOM time | Headful frame time | Headless / headful peak MiB |
| --- | ---: | ---: | ---: |
| Release | 373.15 ms | 422.60 ms | 568.65 / 629.95 |
| 2 MiB boundary | 375.35 ms | 364.95 ms | 567.30 / 634.85 |
| 1 MiB past boundary | 371.20 ms | 497.00 ms | 569.10 / 629.70 |
| Preloaded Apple | 332.60 ms | 336.35 ms | 961.50 / 990.20 |

A diagnostic kernel walked the page tables during address-space destruction, counting userspace read-only 4 KiB leaves backed by the immutable disk. A 64 KiB or 2 MiB group required aligned virtual and physical starts, consecutive frames and identical descriptor attributes. This sums appearances across destroyed roots, including repeated mappings of the same physical bytes. Each of three headless runs per placement showed 1,060,369 archive leaves, eleven eligible 64 KiB groups and zero eligible 2 MiB groups. Each headful run showed 356,239 leaves and no eligible groups. This diagnostic observes teardown and does not count hardware TLB misses. [Per-root counts](archive-page-groups.csv).

A separate [guest page-table experiment](privileged-gigabyte-block.patch) used a single level-one identity block for a uniform privileged 1 GiB region above all user, remap and fork read-only ranges. The existing page-table walker can split blocks on a subsequent finer-grained mapping. The candidate passed the four guest runtime probes and all 72 comparative browser trials. Against its same-batch release control, headless time moved from 385.3 to 385.9 ms and headful time from 353.4 to 366.8 ms. Peak footprint increased by 0.5 and 1.5 MiB respectively. The shipping kernel retains its existing mappings. [Raw trials](privileged-gigabyte-block.csv).

### Aligning Chromium's archive member

Two same-length archives placed the same 60 KiB padding member immediately before or immediately after Chromium. All other member contents and offsets matched. The executable started 64 KiB into the aligned archive and 4 KiB into the control. Both disk lengths were multiples of 2 MiB. Across destroyed roots in one headless launch, the aligned image contained 65,691 eligible 64 KiB groups versus zero for the control. Headful had 21,928 versus three. Counts repeated in three VMs per case. Headless timings were 391.90 and 391.15 ms for aligned and control respectively, versus 391.80 ms on the shipping archive. Headful medians were 413.80, 548.55 and 398.90 ms. [Group counts](view-elf-groups.csv) and [128 startup and footprint trials](view-elf-startup.csv).

For each full 2 MiB virtual range with consecutive archive frames and identical attributes, a second diagnostic recorded the first physical frame's offset modulo 2 MiB. Two prevalent headless offsets were 336 and 432 pages. The most frequent headful offset was 256 pages. Adding 336 pages of trailing zero padding to the aligned image produced 912 eligible 2 MiB groups across headless roots. Adding 256 pages produced 570 across headful roots. These counts describe opportunities for alternative descriptors. The release kept its ordinary 4 KiB leaves in all runs. The shipping, 336-page and 256-page placements gave headless medians of 388.95, 390.05 and 394.70 ms. Headful medians were 396.60, 379.85 and 448.60 ms. [Diagnostic patch](archive-page-groups.patch), [physical offsets](view-elf-physical-residues.csv), [aligned groups](view-shift-groups.csv) and [128 browser trials](view-shift-startup.csv).

### Hardware translation cost on M4 Pro

A [standalone Solo5 probe](translation-cost.c) repeatedly read one byte from each of 8,192 guest pages across 32 MiB. Each VM accessed the same physical bytes with identical read-only permissions under ordinary 4 KiB leaves, 4 KiB leaves carrying the 64 KiB contiguous hint, and 2 MiB block descriptors. For each mapping the probe switched translation roots, invalidated stale translations and warmed the data before timing. All 36 VMs verified the sums for 1,048,576 loads per case. The six possible orders occurred equally often. Median guest elapsed time per load follows. These are privileged data loads on the HVF runner. Chromium also executes unprivileged code with a different working set. [All measurements](translation-cost.csv).

| Page traversal | 4 KiB | 64 KiB hint | 2 MiB block |
| --- | ---: | ---: | ---: |
| Sequential pages | 3.52 ns | 3.52 ns | 7.44 ns |
| Stride of 2,053 pages | 3.21 ns | 3.21 ns | 6.57 ns |

To reproduce, compile the probe with the Solo5 AArch64 guest compiler at `-O2`, including the companion Solo5 checkout's `include` and `tenders/hvt` directories. Link with `-z solo5-abi=hvt` and the empty manifest from `tests/test_time`. Supply 128 MiB to the runner and a guest argument from 0 through 5 to select the order.

The instruction variant links two-instruction functions into the executable segment, invokes one function per page and checks the accumulated return value. This preserves the runner’s stage-two execute permissions. Eighteen VMs per access pattern rotated all six descriptor orders. Median nanoseconds per operation follow. Add `i` to the guest order argument for instruction calls. [Individual measurements](translation-instructions.csv).

| Operation | 4 KiB | 64 KiB hint | 2 MiB block |
| --- | ---: | ---: | ---: |
| Data load, page stride 1 | 3.52 ns | 3.53 ns | 7.82 ns |
| Data load, page stride 2053 | 3.21 ns | 3.21 ns | 6.47 ns |
| Function call, page stride 1 | 31.65 ns | 31.65 ns | 30.85 ns |
| Function call, page stride 2053 | 31.51 ns | 31.51 ns | 30.36 ns |

### Smaller boot mappings for guest code and heap

Two macOS runners filled eight spare boot page-table pages, covering selected 16 MiB windows with 4 KiB translations. The [code-window patch](boot-leaf-text.patch) starts at 0xc0000000. The second runner used the same patch starting at 0xc2c00000 near the managed heap. Both preserved the original physical addresses and descriptor permissions. These changes affect the boot translation root. Guest process mappings remain controlled by Kykeon.

| Workload | Shipping runner | Code window | Heap window | Preloaded Apple |
| --- | ---: | ---: | ---: | ---: |
| Headless, initial | 370.65 ms | 369.30 ms | 373.45 ms | 326.95 ms |
| Headless, repeat | 371.50 ms | 370.70 ms | 375.60 ms | 336.55 ms |
| Headful, initial | 450.10 ms | 376.45 ms | 400.00 ms | 334.15 ms |
| Headful, repeat | 367.15 ms | 444.30 ms | 424.85 ms | 352.10 ms |

The repeat changed the run order and doubled timing trials from 12 to 24 per cell. Both batches included four separate footprint trials per cell. All 352 launches passed. With the code window, repeat peak footprint was 568.95 MiB headless and 644.75 MiB headful versus 569.00 and 622.90 MiB on the shipping runner. The headful timing difference reversed. [Initial trials](boot-leaf-results.csv) and [repeat trials](boot-leaf-repeat.csv).

On persistent guests the code window changed mean time over launches 2–16 from 343.79 to 340.80 ms in the first pair and from 340.99 to 343.49 ms in the second. Peak footprint fell by 6.67 and 4.71 MiB. Apple averaged 217.17 and 221.15 ms with peaks of 704.86 and 705.17 MiB. All 96 launches verified the DOM and successful exit. The shipping runner retains its existing boot mappings. [Persistent trials](boot-leaf-persistent.csv).

### Sharing file-offset records across fork

The browser kernel tracks the initial backing of low guest pages in bands of 512 records. An [experimental runtime change](shared-fork-bands.patch) shares a complete band when an ordinary fork inherits 512 immutable file pages. Each child keeps private page-table entries. A writer first detaches its record array, and address-space teardown releases the last reference. Across three diagnostic VMs per workload, headless startup shared 1,439 arrays and detached eight. The headful probe shared 794 and detached four. These are cumulative events, each representing a 4 KiB record array. [Per-VM counters](shared-fork-band-counts.csv).

In the initial fresh-VM batch, sharing changed headless time from 385.30 to 378.50 ms and peak footprint from 569.0 to 564.8 MiB. The repeat gave 394.75 to 393.05 ms and 569.05 to 565.90 MiB. Headful results reversed: time fell from 405.10 to 362.60 ms initially and rose from 373.35 to 433.40 ms on repetition. Headful peak moved from 630.0 to 624.6 MiB initially and from 623.15 to 628.25 MiB on repetition. All 252 fresh-VM cases passed. [Initial measurements](shared-fork-bands-compare.csv) and [repeat measurements](shared-fork-bands-repeat.csv).

Two 64-launch persistent VM pairs completed successfully. Over launches 2–64, mean startup changed from 360.79 to 352.18 ms and from 355.09 to 354.23 ms. Lifetime peak footprint changed from 1,014.22 to 976.74 MiB and from 990.53 to 983.11 MiB. Apple Container averaged 216.28 and 213.30 ms and peaked at 782.85 and 781.89 MiB. The 384 guest launches checked the computed DOM and exit status. A clean rebuild of the persistent control produced the same hash of loadable segment contents and layout as the benchmark control. [Endurance trials](shared-fork-bands-endurance.csv).

In an earlier 16-launch batch, one candidate VM stopped after 12 successful launches. The driver returned 126 when the next Chromium process exited unsuccessfully. The cause remains unconfirmed. A subsequent three-pair 16-launch batch completed all 144 launches and showed mixed timing and memory results. In the first pair, sharing reduced mean time by 6.30 ms but increased peak memory by 6.58 MiB. In the second pair, it increased mean time by 6.34 ms and reduced peak memory by 16.21 MiB. [Subsequent complete trial records](shared-fork-bands-persistent-all.csv).

A second prototype kept each record array at exactly 4 KiB and allocated a separate reference count only when a child shared it. In nine timing and three peak measurements per cell, headless startup changed from 404.8 to 401.5 ms and 568.1 to 565.8 MiB. Headful changed from 439.4 to 424.6 ms and 650.6 to 617.4 MiB. Across three 16-launch persistent VM pairs this layout changed mean time by +4.04, −0.49 and −7.96 ms and peak by +14.66, −8.11 and +0.15 MiB. Both variants remain experimental. [Separate-refcount patch](fork-band-refcounts.patch), [fresh trials](fork-band-refcounts-startup.csv), [persistent trials](fork-band-refcounts-persistent.csv) and [original variant's initial batch, including successful launches in the interrupted VM](shared-fork-bands-initial-persistent.csv).

### Nested fork with a private page replacement

A [PIE guest probe](fork-archive-depth.c) contains 64 MiB of file-backed read-only data. Each child checks the inherited byte, replaces a page with a private anonymous mapping and writes a distinct value. The parent checks its own bytes after waiting. The guest argument selects two, three or four generations. Build with `zig cc -target aarch64-linux-musl -O2 -fPIE -pie`. Place the ELF payload at offset 4096 or 4608 of a tar disk and pad the disk length to a multiple of 16 KiB.

The two-generation check passed with both payload offsets and with both full-device and forced-extent backing, on the release and both experimental kernels. The instrumented first variant confirmed detachments. The three- and four-generation versions exited with status 3 on the release and both candidates in every disk configuration. Apple Container passed all three depths with the same binary. This establishes a functional limitation in this workload on the shipping guest. The independent cause of the interrupted Chromium run remains unknown. The original candidate passed all four existing runtime probes, the rendering compatibility suite and the private-library checks with both backing modes. [Per-run verification and counters](fork-archive-depth.csv).

### Matched profile lifetimes over 32 launches

Each persistent VM started 32 Chromium processes. In the retain case, each process got a new profile. In the delete case the driver removed that profile after Chromium exited. In the reuse case all processes used the same profile. Both platforms used the same Chromium flags, verified the calculator DOM and exited successfully. A file walk after every browser exit counted regular files and logical bytes. The driver also removed each captured DOM file. Timings span browser exec through exit, excluding the subsequent walk and cleanup. The peak covers the VM lifetime, including cleanup. [Guest driver](profile-lifetime.c) and [all 384 measurements](profile-lifetime.csv).

| Profile lifecycle | Solo5 time / peak MiB | Apple Container time / peak MiB |
| --- | --- | --- |
| Retain each new profile | 338.7–355.4 ms / 862.7–870.0 | 215.0–218.1 ms / 731.1–731.7 |
| Delete each new profile | 345.2–346.8 ms / 800.5–808.3 | 212.6–220.1 ms / 682.9–684.1 |
| Reuse one profile | 331.1–331.9 ms / 788.9–793.1 | 195.3–195.7 ms / 683.1–683.4 |

The ranges cover two independent VMs. Times are means over launches 2–32. Retaining the profiles increased the Solo5 peak by 54.4–69.6 MiB compared with deleting them, versus 47.6–48.2 MiB on Apple. With one reused profile, the Solo5 VM still consumed 105–110 MiB more peak memory.

### Reusing file size and buffer reads during a write

A [Soma VFS experiment](vfs-write-metadata.patch) reads the file size and buffer once when updating an in-memory file. It uses that size to fill a sparse hole and decide whether to update the logical end after copying. Extending a truncated file also reuses the size already read. The existing capacity policy, byte-copy and zero-fill operations remain in place. Soma verification and extraction passed, followed by the four guest runtime checks.

A [checked write probe](vfs-write-cost.c) ran 1,000 cycles in each of six new VMs per platform. Every cycle verified the entire file after dense writes, overlapping-range overwrites, truncation followed by a write beyond EOF, and extension. The same file was reused, so most writes used previously allocated capacity. Median microseconds per syscall follow. [Raw timings](vfs-write-cost.csv).

| Operation | Solo5 release | Solo5 candidate | Apple Container |
| --- | ---: | ---: | ---: |
| Dense 1 KiB write | 2.422 | 2.395 | 0.297 |
| 17-byte overwrite | 2.279 | 2.355 | 0.209 |
| Sparse 1 KiB write after truncation | 2.713 | 2.675 | 0.708 |
| Extend to 16 KiB | 2.365 | 2.353 | 0.670 |

A second 384-launch batch sampled the same host VM process during a 250 ms pause after selected launches. For each pause the table reports the median current physical footprint from repeated host samples. The peak is the lifetime high-water mark observed by that pause, which also includes earlier launches. Every VM produced samples at launch counts 0, 1, 2, 4, 8, 16 and 32. All launches passed. [Checkpoint samples and peaks](profile-lifetime-rest.csv).

| After launch 32 | Solo5 current / peak MiB | Apple Container current / peak MiB |
| --- | --- | --- |
| Retain every profile | 539.6–542.0 / 856.3–865.7 | 730.8–731.3 / 730.8–731.3 |
| Delete each profile | 421.0–422.7 / 800.6–803.8 | 682.3–685.8 / 682.3–685.8 |
| Reuse one profile | 423.9–429.5 / 791.3–792.2 | 681.6–681.9 / 681.6–681.9 |

In the original retained-profile batch, the 32 profiles contained 27.30 MiB of regular-file content per Solo5 VM and 27.32 MiB per Apple VM. Reusing a profile reduced the peak on both platforms. Solo5 had the lower footprint between launches under every lifecycle but reached the higher peak during the run.

Two startup batches appeared to give the VFS patch a 95–98 ms headful advantage against the shipping image. Re-extracting the unmodified Soma source produced a different generated implementation from the shipping build, so those comparisons cannot isolate the patch. In a holdout with both kernels freshly extracted, the headful medians were 378.65 ms for the control and 372.60 ms for the patch. The patch won 23 of 36 timing pairs. The median paired saving was 3.6 ms. Six control launches and eight patched launches exceeded 450 ms. Eight separate footprint pairs gave median peaks of 626.35 and 621.70 MiB. Within-pair order was balanced and shuffled, and all 88 runs passed. The patch remains experimental. [Paired headful results](vfs-write-headful-paired.csv).

In the second shipping-image comparison, median headless startup was 402.25 ms on Solo5, 403.85 ms with the patch, and 357.90 ms on preloaded Apple Container. Median peaks were 567.95, 569.40 and 961.50 MiB respectively. In persistent guests the patch also produced little change under either tested profile lifecycle. [Startup repeat](vfs-write-repeat.csv), [persistent runs](vfs-write-persistent.csv), [instrumented operation counts](vfs-write-operation-counts.csv).

### Chromium diagnostic output during headless startup

Solo5 logged 38 Chromium errors per invocation and preloaded Apple Container logged 25. Each platform retried D-Bus operations and reported 25 errors from those calls. On Solo5 the additional 13 involved renderer OOM adjustment, inotify, CPU initialization, address tracking and udev. The Solo5 console also prints a final screen snapshot, which was excluded from these counts.

Passing `--log-level=3` on both platforms eliminated the Chromium error lines. Solo5 median time moved from 383.8 to 382.6 ms, while Apple moved from 349.2 to 342.05 ms. The corresponding host VM peak medians were 569.3 to 567.8 MiB and 961.2 to 961.5 MiB. Each configuration ran in 12 fresh VMs for timing and three separate VMs for footprint, with randomized order within each round. All 60 runs verified the calculated DOM and successful exit. Suppressing the messages left the startup gap intact. These trials measure the cost of reporting errors and still execute the underlying operations. [Per-launch results and message counts](chromium-log-level.csv).

### Chromium shared-memory file location

Two diagnostic Solo5 launches confirmed that Chromium exercised the requested directory. Under default settings, the trace recorded 85 openat calls on 65 distinct Chromium temporary names directly under /dev/shm. With `--disable-dev-shm-usage`, that count fell to zero, and openat calls on matching names directly under /tmp rose from 6 to 92. Both traced launches returned 42 and exited successfully.

Separate untraced trials shuffled the two configurations on both platforms in each round. Each cell had 12 timings and three independent peak measurements, all in fresh one-vCPU, 4 GiB VMs. Solo5 went from 393.50 ms and 569.3 MiB with its default to 392.15 ms and 568.3 MiB using /tmp. Preloaded Apple Container went from 363.40 ms and 961.5 MiB to 359.75 ms and 961.5 MiB. All 60 launches passed. The alternate location left startup and peak footprint close to their respective defaults. [Individual measurements](chromium-shared-memory-directory.csv).

### Cost of three recurring missing-directory lookups

The default Solo5 trace recorded 30 unsuccessful newfstatat calls each for /sys/fs/cgroup/cpuset/chrome and /sys/fs/cgroup/schedtune/chrome, and nine unsuccessful directory opens for /etc/xdg/vulkan/implicit_layer.d. A static arm64 probe repeated each lookup 2,000 times in six fresh VMs per platform, verified ENOENT on every call, and used the guest monotonic clock. In the listed order, the median costs per call were 3.95, 2.80 and 2.71 µs on Solo5 and 0.35, 0.36 and 0.25 µs on Apple Container. Linux used the same guest UID and the same probe binary. The stat probe used zero flags; the trace prints only the first three syscall arguments.

At the observed Solo5 frequencies, these steady-state costs correspond to 0.227 ms on Solo5 and 0.024 ms on Linux per browser launch. This estimate covers just the three paths and excludes cold-cache effects and Chromium's response to the errors. It gives little reason to special-case those directories in the kernel. [Probe source](startup-missing-directories.c) and [timing samples](startup-missing-directories.csv).

### Receiving messages without ancillary data

Of 2,068 successful or end-of-stream recvmsg calls in a headless trace, 1,955 returned zero control bytes. The median payload was 112 bytes. A [Soma patch](packet-empty-control.patch) used the existing empty-message finalizer when a packet had no descriptors, credentials or truncation to report. Consuming a packet with an empty descriptor list also skipped iterating and clearing that list. The candidate passed the four guest runtime and executable checks, including descriptor passing, credentials, truncated control buffers and peeking.

A [matched probe](packet-empty.c) sent 112 bytes and verified the entire payload and empty control fields on every receive. Across six VMs per build, median send-plus-receive time on stream sockets was 3.029 µs on the rebuilt control, 3.048 µs on the candidate and 0.409 µs on Apple Container. Sequenced packets took 2.487, 2.457 and 0.415 µs respectively. Each VM performed 8,192 exchanges per socket type. [All probe timings](packet-empty.csv).

| Fresh VM, median | Rebuilt control | Candidate | Preloaded Apple |
| --- | ---: | ---: | ---: |
| Headless JavaScript, ms | 387.05 | 385.40 | 354.85 |
| Headless peak, MiB | 568.55 | 568.25 | 961.60 |
| Xvfb verified frame, ms | 439.65 | 433.15 | 359.70 |
| Headful peak, MiB | 632.50 | 640.55 | 989.65 |

Both kernels used the same Soma extraction and release build. Each workload used all six platform orders twice for timing and once separately for footprint. All 108 launches passed. The microbenchmark and browser measurements leave the patch experimental. [Individual browser trials](packet-empty-startup.csv).

In four additional instrumented VMs per build and workload, median synchronous recvmsg dispatch in the headless test was 6.8 ms and 47.8 MiB of cumulative managed allocation on the control and 6.9 ms and 47.3 MiB on the candidate. Clone on the control took 59.5 ms headless and 84.2 ms headful. Mmap took 45.5 and 46.4 ms. These counters run from entry until the handler returns its promise, include synchronous nested work and exclude later asynchronous work. Cumulative allocation measures traffic through the allocator, distinct from peak physical footprint. [Dispatch measurements by syscall](packet-empty-dispatch.csv).

### Which process and mapping requests dominate dispatch?

Four additional control VMs per workload grouped synchronous clone handling by flags and mmap by length, protection and flags. Six fork-style clone calls with flags 0x1200011 took a median 44.44 ms per headless launch and allocated 57.85 MiB cumulatively. Eight calls with the same flags took 66.20 ms and allocated 99.81 MiB per headful launch. This group creates separate address spaces. The measurements include synchronous work performed before dispatch returns its promise. [Counts, time and allocation by request](chromium-clone-mmap-cost.csv).

In the headless trace, opening libvk_swiftshader.so preceded a 17,208,912-byte anonymous reservation and a fixed file mapping. Across the four headless VMs the reservation took 4.89 ms and allocated 14.86 MiB cumulatively. Four shared read-only mappings matching the size of resources.pak took 3.77 ms in total, and four matching icudtl.dat took 2.02 ms. A separate instrumented build isolated the two low allocator actions on the reservation. Choosing the range took 4.50–4.88 µs and recording it took 0.25–0.29 µs. This rules out the range search as the main cost of this reservation. All eight signature runs and eight allocator-action runs passed. [Low allocator measurements](chromium-reservation-actions.csv).

### Fork return time on both platforms

A [preload library](browser-fork-timing.c) timed libc fork from immediately before the call through return in the parent. It recorded successful calls only from processes whose executable resolved to /opt/chromium/chrome. Six fresh VMs per platform and workload ran the same library and Chromium binary. All 24 invocations verified the expected DOM or frame. Within each VM, the observed intervals did not overlap.

| Fresh VM workload | Observed Chromium forks per VM | Solo5 median sum | Preloaded Apple median sum |
| --- | ---: | ---: | ---: |
| Headless DOM | 5 | 39.69 ms | 2.39 ms |
| Verified Xvfb frame | 4 | 36.60 ms | 2.45 ms |

These measurements include libc hooks and time the parent spent waiting to run. The wrapper excludes raw clone calls, other executables and child-side work after parent return. In headful runs the library can also log after frame capture, so the sums do not establish how much earlier a frame would arrive if fork were cheaper. [Per-fork timestamps](browser-fork-timing.csv).

A second [static probe](fork-residency.c) forked after touching private anonymous memory, then had the child verify and overwrite each touched page. Every parent checked that its own pattern survived after waiting for the child. Four fresh VMs per platform and layout each ran seven forks. The medians below pool forks two through seven. The parent-return column can include time when the child ran first. The last column includes child work and exit.

| Parent mapping and access | Parent return, Solo5 / Apple (ms) | Through wait, Solo5 / Apple (ms) |
| --- | ---: | ---: |
| No extra mapping | 0.062 / 0.011 | 0.069 / 0.021 |
| 16 MiB, one page in 16 | 0.591 / 0.018 | 0.598 / 0.263 |
| 16 MiB, every page | 0.999 / 0.044 | 6.356 / 3.835 |
| 64 MiB, one page in 16 | 1.132 / 0.035 | 1.741 / 0.937 |
| 64 MiB, every page | 0.967 / 0.167 | 23.098 / 17.032 |

All 280 forks preserved the parent's contents. Even the dense 64 MiB synthetic parent returned in under 1 ms at the Solo5 median. Chromium's actual address spaces and scheduling produced much larger intervals. [Individual fork and wait timings](fork-residency.csv).

A second 280-fork series added a pipe gate. Each child waited to receive a byte until after its parent timestamped the return from fork. With all 64 MiB touched, the Solo5 parent now returned in 0.099 ms versus 0.173 ms on Linux, while the time through child completion was 26.80 versus 18.50 ms. In the sparse 16 MiB case the parent returned in 0.066 versus 0.017 ms, down from 0.591 versus 0.018 ms without the gate. This isolates the effect of early child execution on the parent-return metric and illustrates why a single-process synthetic fork cannot substitute for the Chromium measurement. [Gated runs with the same isolation checks](fork-residency-gated.csv).

### Deferring instruction-cache invalidation across snapshot fragments

The shipping kernel can synchronize consecutive immutable snapshot pages together. A [single-vCPU candidate](snapshot-fragment-cache.patch) also delayed the final barriers and local instruction-cache invalidation across gaps between copied frames. It retained required data-cache cleaning for each discontiguous range and finished synchronization before guest execution. It passed all four guest runtime and ELF checks.

| Median in fresh VMs | Rebuilt control | Candidate | Preloaded Apple |
| --- | ---: | ---: | ---: |
| Headless JavaScript (ms) | 374.70 | 376.65 | 346.90 |
| Headless peak (MiB) | 567.90 | 567.80 | 961.35 |
| Verified Xvfb frame (ms) | 384.20 | 387.50 | 345.15 |
| Headful peak (MiB) | 617.70 | 635.65 | 991.90 |

Each workload and platform had 12 timings and six separately measured peaks, using all six orders per six rounds. All 108 launches passed. In eight additional preload measurements per Solo5 build and workload, the sum of observed Chromium fork intervals changed from 41.37 to 41.63 ms headless and from 37.33 to 37.44 ms headful. The shipping cache policy was retained. [Startup and footprint](snapshot-fragment-startup.csv) and [fork intervals](snapshot-fragment-fork.csv).

Separate native counters in four VMs per workload and build found a median of only 12 discontinuities among 25,845 headless page records on the control. Measured cache maintenance took 0.209 ms across 554 nonempty synchronizations headless and 0.222 ms across 449 synchronizations headful. The candidate measured 0.240 and 0.196 ms respectively, including cleaning earlier ranges. The intervals include counter-reading overhead. This puts a direct scale on how little startup time this particular batching change could recover. [Maintenance counters and hardware timer frequency](snapshot-fragment-cache.csv).

### Contents of newly copied fork pages

Four headless and four headful launches counted newly allocated immutable frames during each non-VM-sharing clone. For clone flags 0x1200011, six headless calls created a median 18,374 new 4 KiB snapshots (71.8 MiB of cumulative copies). Eight headful calls created 15,766 (61.6 MiB). These count copy operations and do not imply that all pages were resident simultaneously. The median synchronous dispatch sums in this instrumented build were 40.2 ms and 63.9 ms. [Per-call counts](chromium-fork-frame-counts.csv).

Another eight launches inspected new frames in the private-page snapshot path. Of the headless pages, a median 17,146 had more than 128 nonzero 64-bit words and 444 had at most 32. On pages with an available direct archive origin, 15,029 differed in more than 128 words and 287 differed in 32 words or fewer. The counters exclude pages interned by other paths, such as the disk pager. Each count is aggregated within a VM before taking the median. [Page density and differences from the recorded archive origin](chromium-fork-frame-density.csv).

A third eight-launch series tested whether the changed words all differed from their original archive values by the same nonzero additive constant, modulo 64 bits. This held for 673 of 16,272 headless pages with archive bytes (4.1%) and 653 of 13,249 headful pages (4.9%). These numbers limit how much a single-delta representation against the recorded origin could save. The counters examined bytes, and do not identify which ELF relocations produced them. [Delta and mask counts](chromium-fork-word-deltas.csv).

### First accesses to child snapshot mappings

A diagnostic cleared the AArch64 access flag on each nonzero snapshot leaf installed by the private-page path. On the first EL0 access-flag fault it counted a load, store or instruction fetch, restored the access flag, invalidated that translation and retried with the original permissions. Each newly installed child mapping had its own marker, including mappings that reused a previously interned frame. The counters cover guest command execution through exit, including headful teardown. These instrumented runs were used for counts only.

| Median of four Solo5 guests | New snapshot pages installed | Direct first load / store / fetch | Fraction accessed directly |
| --- | ---: | ---: | ---: |
| Headless JavaScript | 25,314 | 587 / 73 / 7 | 2.63% |
| Verified Xvfb frame | 22,229 | 314 / 54 / 6 | 1.68% |

The three headful access medians are taken independently. Reused nonzero snapshot mappings had a higher direct access rate, about 14% in both workloads. A second build also counted lookups of still-marked low frames from the guest kernel, excluding the snapshot walker's own direct lookup of the parent. It added median counts of seven new pages headless and twelve headful. Other kernel paths, changes to PTEs and descendant mappings can bypass these observers. These counts cannot establish that an unobserved page may be dropped. Fork must still preserve the child's original bytes after parent writes, unmaps, exec and exit. [Direct fault counts](snapshot-first-access.csv) and [kernel lookup series](snapshot-first-lookup.csv).

In the controlled guest the child inherited 512 distinct dirty pages. The observer counted zero for an untouched range, 32 for a read or write on every sixteenth page, 512 for reading them all and 32 kernel lookups for sending every sixteenth page through a pipe. Pipe data and parent isolation were checked. The diagnostic wires syscall 500 to observe_window for the test range and reads observe_stat indices 0–19 at command exit. [Observer patch](snapshot-first-access.patch), [guest control](snapshot-access-control.c) and [validated counts](snapshot-first-controls.csv).

### Store instructions for immutable fork copies

A [candidate snapshot copy](snapshot-store.patch) issued AArch64 non-temporal store pairs for each newly allocated 4 KiB immutable frame. A first randomized comparison used twelve startup trials and six independent peak measurements per workload and platform. The rebuilt control and candidate took 376.10 and 373.85 ms headless, with peaks of 568.25 and 567.80 MiB. Headful medians were 401.40 and 375.40 ms, with peaks of 623.65 and 645.80 MiB. Preloaded Apple measured 341.00 ms / 961.55 MiB and 354.30 ms / 990.15 MiB respectively. All 108 trials passed. [Initial comparison](snapshot-store-startup.csv).

A separate 144-launch holdout added an otherwise identical loop using ordinary paired stores. Headless medians were 364.75 ms on the control, 364.75 ms with that loop, and 365.25 ms with non-temporal stores. Headful medians were 356.10, 362.80 and 361.60 ms. Each build supplied 18 timings and six independent peak measurements per workload. During four separately instrumented launches per build and workload, the summed dispatch time for fork-style clones with flags 0x1200011 changed from 40.49 to 39.74 ms headless and from 62.09 to 62.22 ms headful. All four runtime and ELF checks passed. The holdout did not reproduce a startup gain, so the shipping copy routine remains in use. [Holdout](snapshot-store-holdout.csv) and [fork dispatch measurements](snapshot-store-fork.csv).

### Snapshot bytes at final release

An instrumented kernel remembered the original low physical address when an identity-mapped user page produced a new immutable snapshot. At the immutable frame's final reference release, it compared all 4 KiB with the bytes then at that address. Among the identity-source frames released by command exit, 99.88% matched headless and 99.95% matched headful (medians of four VMs each). The headless median was 24,303 identity-source frames created. Some headful frames still had references at command exit. The comparison can miss a write followed by restoration, and the original physical address can be reused. Several comparisons differed in every VM. A design that shares the original frame would need ownership and write protection across both user and kernel access, including address reuse. [Per-VM release and direct-access counts](snapshot-source-at-release.csv).

### Encoding newly copied snapshot pages

Two headless and two headful diagnostic launches sampled one newly interned 4 KiB frame per 64, rotating the sampling offset across groups. Independent LZ4 blocks compressed the 404-page headless samples to 34.6–34.8% of their original bytes and the 354-page headful samples to 33.8–33.9%. All pages decompressed byte-for-byte. These sizes exclude storage metadata. [Sample counts and sizes using host LZ4 1.11.1](snapshot-page-compression.csv).

The same arm64 executable timed encoding and decoding one sample corpus per workload in four fresh VMs per platform. Each VM used a warm-up, then four rounds in rotated order with full round-trip validation after each timing. LZ4 1.10.0 used an initialized reusable state, resetting its dictionary for each page. A separate build tested a fixed dictionary of up to four 34-bit prefixes, packing each 64-bit word into a 32-bit index and literal when possible and copying the page otherwise. Each build also measured raw copies. [Probe](snapshot-codec.c), [word encoding](snapshot-word-pack.h), and [per-VM results](snapshot-codec-cost.csv).

| Headless sample in Solo5 | Mean stored bytes/page | Median encode ns/page | Projected encode time for 25,314 pages |
| --- | ---: | ---: | ---: |
| Raw copy, LZ4 build | 4,096 | 99 | 2.5 ms |
| LZ4, acceleration 1 | 1,414 | 4,236 | 107.2 ms |
| LZ4, acceleration 16 | 1,682 | 3,543 | 89.7 ms |
| Raw copy, word-packing build | 4,096 | 108 | 2.7 ms |
| Word packing with raw fallback | 3,527 | 394 | 10.0 ms |

The projections multiply per-page probe time by the observed new snapshot mapping count. They exclude allocation, page-fault handling and storage alignment. In the headful corpus, LZ4 at acceleration 16 projected to 80.3 ms and word packing to 9.3 ms. These measurements favor avoiding unnecessary copies over encoding every page during fork.

### CPU tuning and time to the first Chromium constructor

With the shipping Soma kernel, a preloaded diagnostic library timestamped its constructor and a static parent timed exec through successful child exit. Across eight fresh VMs per workload and platform, the median from exec to that constructor during calculator startup was 25.12 ms on Solo5 and 9.68 ms on preloaded Apple Container. The full instrumented launch took 383.09 and 342.73 ms respectively. Printing the Chromium version took 24.56 and 9.64 ms to the constructor. The interval includes exec, dynamic linking and initialization up to the marker. [Per-launch intervals](current-constructor.csv)

Building the guest's lx_stubs.c with Clang -mtune=apple-m4 preserved the target instruction set and changed the guest image digest. Rebuilding with the default -O2 reproduced the shipping image byte for byte. Headful median startup improved from 524.0 to 374.2 ms in the first batch and regressed from 367.8 to 433.4 ms in a randomized repeat. Headless moved from 362.6 to 367.8 ms, then from 369.8 to 368.9 ms. All 120 launches passed. The repeat included the preloaded Apple control at 346.0 ms headless and 346.3 ms headful. The release retains the generic compiler settings. [Native tuning trials](native-cpu-tuning.csv)

### Reusing cleared guest memory across Chromium processes

Rebuilding the ELF lifetime candidate on the current browser tree produced SHA-256 46345ca6c5e9129d255c199f91d94bc11e4e0b34b86220b513e5380e357ce929. All five fork, failed-exec and threaded controls passed. Two one-vCPU, 4 GiB VMs per platform each launched 16 calculators with fresh profiles and checked the DOM and exit status. Excluding launch one, the per-VM means were 343.8 and 343.9 ms on the ownership kernel and 213.8 and 214.9 ms on Apple Container. Host VM lifetime peaks were 1,021 and 1,018 MiB versus 705 and 704 MiB. [Launch measurements](current-image-reuse.csv)

Two checked Soma placement alternatives first look for a released dirty interval that can satisfy the requested alignment. One requires an exact rounded size. The other accepts any fitting dirty interval. Both fall back to the original placement logic, including adjacent runs. Build them with `build-experiment.py --dirty-placement exact` or `--dirty-placement any`. Three rounds rotated the order of the original policy and both alternatives. Every VM completed 16 launches.

| Policy | Median per-VM mean over launches 2–16, ms | Median VM lifetime peak, MiB |
|---|---:|---:|
| Original ownership allocator | 347.9 | 1,026.7 |
| Exact dirty range | 362.3 | 1,043.4 |
| Any fitting dirty range | 351.3 | 1,008.7 |

In one additional instrumented VM per policy, the allocator's clearing callback submitted 22.46, 22.54 and 22.60 GiB respectively through the large-clear path, cumulatively across 16 launches. At 24 MHz, the measured time in small and large clears combined was 108, 108 and 115 ms respectively across all launches. Those times exclude subsequent accesses to the cleared pages. [Placement trials](dirty-placement-persistent.csv) and [clear counters](dirty-placement-clears.csv).

The 256 KiB first-write snapshot prototype also ran with this ownership kernel. Two VMs per mode each completed 16 launches. Enabling snapshots increased the means for launches 2–16 from 363–368 to 380 ms and the VM lifetime peaks from 1,018–1,027 to 1,051–1,058 MiB. [Persistent write-watch trials](current-watch-persistent.csv)

### Executing a replacement image from a worker thread

A child process starts two pthreads and replaces itself from the leader, the worker, or whichever reaches exec first. The replacement reports PID and TID through a pipe inherited across exec. The parent requires exactly one report, its original child PID as both identifiers, and exit zero. On Apple Container all three modes passed eight rounds. Both the shipping and ELF ownership guests passed the leader and race modes but failed the forced-worker case on round one. The replacement exited zero and reported PID 3 with TID 4. This separates a thread identity defect common to both guest images from the second-launch allocation failure. [Probe](exec-winner.c) and [results](exec-winner.csv).

### Private-frame pool reclamation

The experimental build accepts `--discard-idle-frames` to extend idle discard to completely released private-frame chunks. Across two 32-launch VMs, the additional sweep lowered final idle host footprint by about 115 MiB. Startup and peak footprint still favored Apple Container. [Build instructions, paired measurements and validation](frame-discard/README.md).

The [fork layout comparison](fork-layout/README.md) measures the effects of namespace, page contents and Chromium parent working-set size on private snapshot creation.
