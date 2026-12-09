# Warm Chromium child startup

Three one-vCPU, 4 GiB Kykeon VMs each launched 16 new headless browser processes and checked the computed DOM and successful process exit. The experimental ownership kernel used the same allocator, timer and every-wait discard settings as the [preceding repeated-launch comparison](../../renderer-script-entry/named-sockets/README.md). The guest measured elapsed time in each clone action and time executing nested guest userspace. The first launch in each VM warmed its files.

| Warm launch measurement | VM 1 | VM 2 | VM 3 |
|---|---:|---:|---:|
| Clone calls per launch | 113 | 113 | 113 |
| Synchronous clone dispatch, excluding nested userspace (ms) | 70.38 | 69.11 | 70.60 |
| Starting children, excluding nested userspace (ms) | 41.43 | 41.14 | 41.65 |
| Preparing copy-on-write mappings (ms) | 27.58 | 26.97 | 27.81 |
| Copying descriptor tables (ms) | 0.09 | 0.09 | 0.09 |

Each cell is a median across launches 2–16 in that VM. A clone call can immediately run its child, so time attributed to starting the child includes work by the newly scheduled child. It can also include host descheduling. The per-action rows are included in the overall dispatch row. [All clone actions](clone-stages.csv) and [timing instrumentation](clone-timing.patch)

## Work inside child startup

A second three-VM series used an exclusive timer while the synchronous child-start callback was active. A nested operation stopped its parent's timer until it returned. Across warm launches, the median recorded time was 43.9 ms, including 16.2 ms in mmap, 6.0 ms in execve, 4.0 ms in the scheduler's thread-scope callback, 2.4 ms in munmap and 2.4 ms executing guest userspace. The median launch issued approximately 620 mmap calls and five execve calls while a child-start callback was active. These costs are already included in synchronous clone timing. [Exclusive child-start observations](spawn-actions.csv) and [probe](spawn-timing.patch)

The initial budget experiments retained the original queue check, 250 µs deadline and subsequent 640-trap turns. An initial prototype modified a shared scheduler helper. Entry counters were zero in the browser workload, so its timings were discarded. The browser's actual spawn callback starts immediately when there are no paused callbacks and otherwise defers the child. The verified Soma variants changed only the immediate branch.

The 32-trap budget was used a median of 67 and 66 times per warm launch in two instrumented VMs. Synchronous child-start time outside nested userspace fell to 5.1 and 5.7 ms. With a 128-trap budget, the immediate branch ran a median of 92 times in each VM and the corresponding times were 17.3 and 18.2 ms. A shorter callback leaves the child with more work to do after it yields. [32-trap source change](first-32.patch), [128-trap source change](first-128.patch) and [actual entry counts and timings](child-turn-counts.csv)

In the 16-round untraced comparison, the shorter synchronous child-start time did not translate into a quicker verified frame. In the 32-trap case, the frame took 615.3 ms versus 401.3 ms on release and 356.9 ms on preloaded Apple. The 128-trap case took 400.7 ms. Peak frame footprints across eight separately observed rounds were 658.8, 638.2, 989.6 and 639.3 MiB respectively. One release timing was rerun after the offline launcher reported a socket reset during teardown following a successful guest exit. [Fresh child-budget runs](short-fresh.csv)

| Sixteen-launch headless series | Mean warm launch (ms) | Mean instructions (billions) | Final peak (MiB) |
|---|---:|---:|---:|
| Ownership control | 387.7 | 3.862 | 684.2 |
| 32 traps | 382.3 | 3.805 | 686.3 |
| 128 traps | 385.6 | 3.853 | 680.3 |
| Apple | 230.7 | 1.770 | 704.0 |

The table reports medians across three VMs. Per-VM time and instructions use launches 2–16. [Repeated headless measurements](short-repeated.csv)

## Longer first turns

The 1,280- and 2,560-trap variants preserve the normal budget on every subsequent turn. Both shorter and longer source variants passed Soma verification, extraction and the runtime tests. Two independent sets of 16 timing rounds and eight separate footprint rounds used all orders in aggregate. The first comparison also tested headless startup. [1,280-trap patch](first-1280.patch), [2,560-trap patch](first-2560.patch), [initial comparisons](long-fresh.csv) and [frame repeat](long-frame-repeat.csv)

| Verified frame | Initial time (ms) | Repeat time (ms) | Initial peak (MiB) | Repeat peak (MiB) |
|---|---:|---:|---:|---:|
| Release | 577.7 | 433.2 | 642.7 | 634.2 |
| 1,280 traps | 428.1 | 398.9 | 633.0 | 634.3 |
| 2,560 traps | 425.5 | 398.7 | 625.3 | 650.6 |
| Preloaded Apple | 371.1 | 358.1 | 989.2 | 989.6 |

The 1,280-trap budget ran a median of 105 and 103 times per warm launch in two instrumented VMs. Synchronous child-start time outside guest userspace rose to 74.3 and 75.9 ms. With 2,560 traps these figures were 107 immediate turns in each VM and 126.8 and 126.7 ms. The frame measurements therefore reward doing more child work before returning to the parent even though the clone call itself takes longer. [Verified entry counts](long-child-counts.csv)

The 1,280-trap variant reached the frame sooner in 10 of 16 initial pairs and 11 of 16 repeat pairs. Its median paired advantage fell from 89.8 to 11.4 ms. Headless startup was essentially unchanged in the first comparison. In the 16-launch headless series, the 2,560-trap variant reached 747–753 MiB peak across three VMs, versus 675–681 MiB on the ownership control. [Repeated launches](long-repeated.csv)

Two 64-launch VMs per configuration checked whether the 1,280-trap advantage persisted. Each pair below gives the individual VM results. Time, host VM process CPU and instructions are means across launches 2–64. Peak memory is the host VM process lifetime peak at launch 64. All 384 launches verified the DOM and successful browser exit. [Per-launch observations](long-sustained.csv)

| Configuration | Browser time (ms) | Host VM CPU (ms) | Instructions (billions) | Peak (MiB) |
|---|---:|---:|---:|---:|
| Ownership control | 390.3 / 386.1 | 390.4 / 386.0 | 4.067 / 4.060 | 945.8 / 942.8 |
| 1,280 traps | 383.7 / 379.4 | 383.8 / 379.5 | 4.065 / 4.056 | 935.0 / 937.2 |
| Apple | 209.6 / 209.5 | 204.9 / 204.4 | 1.770 / 1.773 | 781.3 / 781.7 |

Both Kykeon pairs saved about 6.6 ms per warm launch. The peak fell by 10.8 and 5.6 MiB respectively. The Apple comparison leaves a gap of about 172 ms in browser time and 155 MiB in peak memory.

## Memory-mapped file reads

A separate three-VM probe timed mmap across the entire headless launch. It timed primitive calls within the canonical mapping program and the synchronous portion of its file-read promise. Across launches 2–16, median time inside the file-read callback was 16.1 ms. Allocating took 6.4 ms, reserving took 5.1 ms and removing mappings took 2.6 ms. Another 8.9 ms fell outside the instrumented operations and wrappers. Timing a file-read callback covers its synchronous work through promise return. The costs inside child startup are a subset of this workload-wide measurement. [First mapping probe](mapping-actions.csv) and [file-read accounting](mapping-read.csv), [probe](mapping-timing.patch) and [VFS callback comparison](file-operations/README.md)

In three additional 16-launch VMs, a probe identified each mmap file-read request by inode, file offset and requested length. On launches 2–16, a median of 495 calls requested a range already seen during that launch. Those calls accounted for 121.9 MiB requested and 9.78 ms of synchronous callback time. A further 167 calls first seen that launch matched an earlier launch, accounting for 68.5 MiB and 4.84 ms. The remaining 84 calls accounted for 7.4 MiB and 0.44 ms. These figures are independent medians. The range table had capacity throughout. Range matches do not establish that file contents stayed unchanged or that the requested bytes were copied. [Per-launch range measurements](mapping-read-shapes.csv)

A second probe attributed those calls to their backing file. For a disk-backed node it matched the current data offset to the exact member of the guest root tar. It grouped memory-backed files separately. Three VMs completed 16 verified launches each. In every launch the file totals reproduced the independent range totals exactly for calls, requested bytes and callback time.

On the 45 warm launches, distribution shared libraries accounted for a median of 494 of the 495 same-launch repeat reads, 121.2 MiB requested and 9.78 ms of the 9.87 ms spent on repeats. The largest individual repeat contributors were libc at 0.72 ms, GnuTLS at 0.68 ms and GLib's GIO library at 0.64 ms. SwiftShader had the highest total file-read time at 1.56 ms and a median of zero same-launch repeats. These measurements limit the direct savings available inside the read callback. They exclude work such as reserving the address range and later page faults. [Per-file observations, gzip CSV](mapping-read-files.csv.gz)

## Library alignment and the longer first turn

Five configurations each ran two VMs with 64 retained-profile headless launches. The second set reversed the order. Both Kykeon kernels used the ownership changes and the same discard settings. The [archive preparation](../../loader-audit/segment-alignment/README.md) reduced the ELF segment alignment of eligible distribution libraries from 64 KiB to 4 KiB. The combined configuration also used a 1,280-trap first turn. All 640 runs checked the calculator result and browser exit. Each pair gives the two per-VM means for launches 2–64 or the lifetime peak measured at launch 64. [Individual launches](aligned-child-sustained.csv)

| Configuration | Browser time (ms) | Host VM CPU (ms) | Instructions (billions) | Peak (MiB) |
|---|---:|---:|---:|---:|
| Ownership control | 394.5 / 388.1 | 394.6 / 388.2 | 4.058 / 4.069 | 930.7 / 931.2 |
| Longer first turn | 422.3 / 387.1 | 422.3 / 387.2 | 4.073 / 4.052 | 938.3 / 949.2 |
| Aligned libraries | 390.8 / 368.8 | 390.7 / 368.7 | 3.828 / 3.825 | 898.9 / 899.7 |
| Aligned libraries and longer first turn | 390.2 / 367.2 | 390.2 / 367.2 | 3.825 / 3.805 | 897.5 / 902.7 |
| Apple | 222.2 / 212.2 | 218.1 / 207.1 | 1.772 / 1.771 | 781.9 / 781.4 |

Alignment accounted for most of the reduction in instructions and peak memory. Adding the longer first turn to the aligned libraries saved 0.6 and 1.5 ms per launch, with a mixed effect on peak. The earlier sustained timing advantage for the longer turn alone did not repeat in both VMs.

Three additional instrumented VMs used the same kernel and marked driver as the per-file probe above, with 86 distribution libraries aligned. Median same-launch repeat counts stayed at 495, totaling 121.9 MiB requested. Synchronous time in these calls rose from 9.87 to 10.21 ms. The earlier loader trace found fewer address reservations and unmaps with alignment. The new measurements show the instruction savings occurred without a reduction in repeated file-read volume. [Aligned per-file observations, gzip CSV](aligned-mapping-read-files.csv.gz)

The action counters in those same guests show where the alignment change took work out of the kernel. Across the 45 warm launches per archive, the median reserve count fell from 1,432 to 780 and time in that operation fell from 4.75 to 1.24 ms. Mapping removals fell from 716 to 390 and from 2.49 to 0.61 ms. Allocation counts stayed near 520 while their median time fell from 5.93 to 4.27 ms. These exclusive timers measure the synchronous portion of each mapping action. [Per-launch mapping actions](aligned-mapping-actions.csv)

Fresh-VM comparisons used 16 timing rounds and eight separately sampled footprint rounds for each workload. All 192 launches verified the computed DOM or visible pixels. Apple preloaded the guest files before its browser timer began. The table gives medians. [Fresh measurements](aligned-child-fresh.csv)

| Configuration | DOM (ms) | Frame (ms) | DOM peak (MiB) | Frame peak (MiB) |
|---|---:|---:|---:|---:|
| Release | 426.3 | 482.5 | 568.8 | 633.9 |
| Aligned libraries | 413.9 | 464.3 | 550.8 | 602.5 |
| Aligned libraries and longer first turn | 405.8 | 429.2 | 550.8 | 607.6 |
| Preloaded Apple | 357.6 | 367.1 | 961.6 | 991.2 |

A separate holdout ran 12 timing and six footprint rounds, using all six platform orders in each block and alternating the order of the two workloads. The combined headless result repeated at 397.3 ms and 550.2 MiB, against 413.6 ms and 568.1 MiB on release. It was faster in 11 of 12 timing pairs and used less memory in all six footprint pairs. Apple took 357.7 ms and peaked at 961.8 MiB. The combined frame took 437.8 ms and peaked at 635.1 MiB, against 416.7 ms and 644.8 MiB on release and 357.8 ms and 989.7 MiB on Apple. It was faster in five of 12 frame pairs. All 108 holdout launches passed. The combined guest also verified the text and glyph fixture, printed Chromium's version and read the exact green RGBA pixel from its SwiftShader WebGL 2 renderer. [Holdout observations](aligned-child-holdout.csv)

The prepared headless archives and kernels in this checkout can run the combined configuration from the repository root. This command returned the calculator value 42 and exited successfully.

```sh
SOLO5_HVT_READONLY_BLOCK=rootfs python3 ../kykeon/scripts/run-hvt-offline.py service \
  _build/solo5-hvt --mem=4096 --block:rootfs=_build/dso-align/rootfs.tar --block-sector-size:rootfs=4096 \
  -- _build/first-child-1280/release.hvt --cwd=/home/browser --env=HOME=/home/browser \
  --ipv4=192.0.2.1/32 --ipv4-only=true --console=raw --stdin-null --timeout=30 \
  '--cmd=/opt/chromium/chrome\ --headless\ --disable-features=WebUIOmniboxPopup,WebUIOmniboxAimPopup\ --disable-gpu-shader-disk-cache\ --user-data-dir=/tmp/browser-profile\ --dump-dom\ file:///fixtures/calc.html'
```

Two 16-launch VMs per configuration also sampled the guest program counter and link register. The tender requested an interrupt roughly every 500 µs. The analysis used launches 2–16, excluding the driver's explicit rest periods, and resolved addresses against each kernel's own symbol table. The control supplied 15,733 samples and the combined guest supplied 14,720. About 40% in each were guest executable code or unresolved addresses. The largest resolved symbol on both was the native copy routine at 8.1%. On the combined guest, 702 of its 1,187 copy samples returned to `lx_poke_ba` (copying from a bigarray into guest memory), 339 to `snap_intern` (saving page snapshots), and 119 to `lx_memmove`. This samples time spent copying across the entire launch, including calls outside the mmap probe. Sampling measurements are separate from the untraced latency results. [Per-launch PC counts, gzip CSV](aligned-pc-samples.csv.gz) and [copy return sites](aligned-copy-callers.csv)

The [copy and snapshot comparison experiments](memory-primitives/README.md) tested two of the native routines identified by these samples.

A [scheduler comparison](syscall-return/README.md) measured the cost of returning from a system call and consuming the next register action.

### Isolating the SwiftShader library

The application-bundled SwiftShader library lies outside the directory changed by the distribution-library experiment. A separate archive changed only its four ELF load segment alignment fields at offsets 168, 224, 280 and 336 from 65,536 to 4,096. The original library had SHA-256 `8ff607f6793eecef8109a74016aaedb703fa066d48bf5443998b5bf0aa59ac49`. Each of the three resulting whole archives differed from its control by eight bytes. With both versions, WebGL 2 identified the SwiftShader Vulkan renderer, returned the green pixel (0, 255, 0, 255), and reported zero GL errors.

In 12 fresh timing rounds and six separate footprint rounds, the headless release and single-library variant took 412.4 and 409.0 ms and peaked at 567.3 and 566.9 MiB. The paired median was 1.2 ms slower for the variant. Frame medians were 400.3 and 578.1 ms, with peaks of 624.5 and 640.2 MiB. Separate traced display launches logged 1,037 and 1,026 openat path calls before the verified frame, with no recorded SwiftShader open in either trace. These data cannot attribute the frame difference to loading the modified library. Apple took 354.3 ms headless and 353.2 ms through the frame. [Fresh measurements](swiftshader-fresh.csv)

Three further 16-launch VMs per configuration gave median warm per-VM means of 402.7 ms on the ownership control, 408.3 ms after changing SwiftShader alone, and 235.9 ms on Apple. The median lifetime peaks at launch 16 were 681.6, 674.9 and 704.5 MiB respectively. This narrower change did not reproduce the headless timing gain of aligning the distribution libraries. [Repeated launches](swiftshader-repeated.csv)

## Background networking on the offline workload

The browser flag `--disable-background-networking` was compared with the existing command on both platforms. Each fresh-VM comparison used the same calculator, Chromium binary and verifier. The independent frame repeat mounted identical script directories for both Apple configurations. Both batches ran all 24 platform-and-setting orders. Sixteen rounds measured time and eight separately sampled peak physical footprint. The first batch restarted after an Apple launcher failed to locate its script, before that partial set contributed any results. [All fresh runs](background-fresh.csv) and [frame repeat](background-frame-repeat.csv)

| Verified frame, Kykeon medians | Default | Background networking disabled | Paired difference, disabled minus default |
|---|---:|---:|---:|
| First batch, ms | 474.5 | 439.8 | -0.5 |
| First batch, MiB | 622.9 | 639.8 | +7.9 |
| Repeat, ms | 419.7 | 493.8 | +14.0 |
| Repeat, MiB | 655.0 | 647.9 | -3.8 |

Three 16-launch VMs per configuration also ran on each platform. The median of the three per-VM means over launches 2–16 was 393.9 ms on Kykeon with the default command and 413.4 ms with the flag. Median final peak footprint rose from 675.9 to 681.3 MiB. On Apple the times were 243.7 and 239.7 ms, with final peaks of 704.5 and 704.2 MiB. The raw data retain a 15.43 s Kykeon launch in the flag group, with 453 ms of measured VM CPU during the interval. Its cause is unknown. [Repeated launch measurements](background-repeated.csv)

### Where the two-argument OCaml call helper was sampled

Resolving both registers from the existing aligned-child samples located 527 control samples and 507 combined-guest samples in caml_apply2. Disassembly of the combined kernel shows that a closure with arity two takes a direct branch. Other arities take a path starting at byte offset 56 that invokes the closure and uses its result for the remaining argument. In the combined kernel, 288 samples landed in that latter path. In 234 samples the link address pointed back inside caml_apply2 itself, so the saved link alone cannot identify the original caller. In 150 samples it pointed into a Soma effect worker, including 44 in run_invoke and 72 in the two advance functions. These are samples of execution time; a closure invocation can span multiple sampling points or none. [Per-offset and link-site samples](apply2-samples.csv) and [separate effect-worker benchmarks](../effect-workers/README.md)
