# Measuring copy-on-write fork backing on Apple Silicon

The probe populates 64 MiB in spans across a 1 GiB guest window. It compares an in-guest SIMD copy of the populated spans with a Mach copy-on-write remap of the whole window. The tender republishes the destination with HVF. Each method runs in a fresh VM. Parent and child write independently before the probe verifies retained contents. The unpublished control deliberately skips republishing and fails guest verification on the test host.

Build and run on arm64 macOS from this directory.

```sh
clang -O2 -Wall -Wextra -Werror window.c guest.S -framework Hypervisor -o /tmp/hvf-window
codesign --force --sign - --entitlements ent.plist /tmp/hvf-window
/tmp/hvf-window remap 1024 64 64 1
/tmp/hvf-window guest-copy 1024 64 64 1
```

Medians on an M4 Pro for 64 KiB spans across six shuffled rounds. Footprint is the host process physical footprint after sparse access and after full verification. All 72 positive trials passed across the three span sizes in windows.csv.

| Method | Children | Capture ms | Sparse access ms | Sparse MiB | Verified MiB |
|---|---:|---:|---:|---:|---:|
| Guest copy | 1 | 7.5 | 0.9 | 130.7 | 130.7 |
| Mach remap | 1 | 2.4 | 2.0 | 82.7 | 130.7 |
| Guest copy | 3 | 22.5 | 2.6 | 259.7 | 259.7 |
| Mach remap | 3 | 3.2 | 5.6 | 115.7 | 259.7 |

A separate Chromium diagnostic retained eager frames and compared a sample of complete 4 KiB frames with private Mach snapshots at address-space release. Four headless runs each agreed on 381 pages and closed all eight snapshots. Four headful runs each agreed on 281 pages and still held one snapshot at the final reporting point. Acquisition across all forks took 22–28 ms per run. The diagnostic measures snapshot fidelity and cost. Browser startup with deferred frame materialization requires a separate end-to-end test.

The experimental guest and tender patches preserve the code that produced these results. Apply each guest patch to unikernel-browser and its corresponding tender patch to solo5-mac/solo5 before building. Enable the experimental hypercall with HVT_FORK_DIAG=1 in the tender environment. For the smaller window, apply small-guest.patch over lazy-guest.patch. The diagnostic exposes fork_diag_stat to the guest logger. The ten fields appear in order after the case and run columns of browser-samples.csv.

The lazy variant keeps host snapshot handles private to the tender. A tagged, inaccessible guest PTE causes the guest to request a 4 KiB page on first access. A root retains references to its inherited handles until release. The prototype falls back to the eager path when it cannot acquire a snapshot. Treat these patches as benchmark artifacts.

## Browser results

All 64 prototype A/B launches passed. Full-window snapshots increased headless startup from 359 to 418 ms and peak VM footprint from 568 to 601 MiB across nine pairs. Xvfb to verified digits increased from 373 to 617 ms and peak footprint from 624 to 717 MiB. The 64 MiB window also lost across seven pairs, increasing headless time from 357 to 372 ms and headful from 350 to 452 ms. Each pair used the same guest and tender binaries with the feature toggled. The release retains eager copying.

The M4 Pro release comparison used one vCPU and 4 GiB per fresh VM. The guest image SHA-256 was 44927a74e3a366b3f5cef41fe13fb469ea89ba3a4457bf3913007d9d1d847b36. Each VM ran the calculator DOM or headful digit-readback fixture. The fresh comparison alternated platforms for eight trials each. Lifecycle time spans platform launcher invocation through exit, including VM startup and teardown. The separate preloaded comparison alternated platforms for six trials each and timed the browser phase. Apple Container loaded Chromium and libraries into the Linux page cache before timing. The host file cache remained available. Memory is the lifetime peak physical footprint of the host VM process, including cached pages. Values are medians.

| Comparison | Platform | Headless browser ms | Headless lifecycle ms | Headless peak MiB | Headful browser ms | Headful lifecycle ms | Headful peak MiB |
|---|---|---:|---:|---:|---:|---:|---:|
| Fresh | Kykeon | 359 | 545 | 569 | 396 | 622 | 646 |
| Fresh | Apple Container | 753 | 1504 | 672 | 716 | 1498 | 688 |
| Preloaded Apple | Kykeon | 366 | — | 568 | 397 | — | 633 |
| Preloaded Apple | Apple Container | 330 | — | 962 | 343 | — | 990 |

[Raw release and prototype measurements](startup.csv)

## Preserving fork pages on first write

The standalone trap.c probe fills 64 MiB in a single-vCPU VM, then either copies it eagerly in guest code or write-protects the guest range at the HVF level. On the first guest write to a protected 16 KiB host page, the tender preserves the original bytes and restores write permission. The probe verifies every word in the parent and snapshot views. Build it like window.c with guest.S, then run with the method (trap or eager) and the write stride in host pages. Each of seven rounds shuffled the fourteen cases.

At one write per 64 pages, capture plus guest writes took 0.39 ms with write trapping versus 6.87 ms with eager copying. VM-process peak physical footprint was 68.0 versus 129.8 MiB. Writing every page reversed the result at 15.90 versus 6.96 ms and 193.8 versus 129.8 MiB. These are medians from a controlled single-snapshot workload. [All 98 probes](trap.csv)

A separate Chromium diagnostic retained eager frames as an oracle and registered each eligible low identity-backed page. At root release it checked each original 4 KiB frame against live source bytes or the preserved 16 KiB page. All four headless trials agreed on 24,457–24,459 frames each, with 32–33 trapped writes. Four headful trials agreed on 17,971–17,973 released frames each and retained one root at the reporting point. An additional sparse diagnostic registered one eligible page per group of 64. [Oracle observations](watch-oracle.csv)

Two browser prototypes used these preserved pages to supply child mappings on demand. Each pair used the same binary, with the experimental tender feature toggled. Nine fresh VMs per variant and workload each produced the expected DOM and exited or rendered the expected digits. Wall times exclude VM boot. Peak memory comes from the macOS VM-process lifetime physical footprint. All figures are medians.

| Registration | Headless eager / deferred ms | Peak MiB | Headful eager / deferred ms | Peak MiB |
|---|---:|---:|---:|---:|
| Individual page | 375.4 / 408.9 | 568.1 / 552.7 | 389.0 / 571.8 | 630.7 / 651.3 |
| 256 KiB band | 360.2 / 365.2 | 568.6 / 553.3 | 356.0 / 453.8 | 621.5 / 638.6 |

The band experiment encountered an HVF level-three translation fault on a write to an armed page. Retrying that precise class of write after preserving the page allowed the tests to complete. Write trapping reduced the headless footprint. Both prototypes missed the startup target. Direct writes from the tender, including zeroing a range and reading block data into guest memory, require coverage before these prototypes could supply isolation in the release. The oracle checked guest contents for these workloads only. [Browser measurements](watch-startup.csv)

The tender patches apply in all, lazy, band order to solo5-mac/solo5. For the guest, apply all for the oracle, or lazy followed by band for deferred materialization. These are experimental patches. The release uses eager copying.

A 16-launch persistent-VM comparison using the release-based images did not reach a timing result. The shipping image itself reproduced the second-launch ET_DYN reservation failure in the repeated-launch driver. The same-binary eager control failed as well. Earlier persistent measurements using a kernel with ELF-lifetime changes are a separate baseline.
