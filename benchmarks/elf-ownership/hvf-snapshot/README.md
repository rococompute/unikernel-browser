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
