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
