# Returning heap pages on brk shrink

Two VMs per platform and setting ran the same 16 Chromium launches with the calculator and fresh profiles. All 128 launches verified the DOM and exit status. Each VM used one vCPU and 4 GiB. The second series reversed the order. A separate invocation of the fixture's dynamic loader with `--list-tunables` reported `0x10000` for `glibc.malloc.trim_threshold` in both guests with the override and `0x0` with the environment unset.

| Guest and setting | Median launches 2–16 in each VM (ms) | Lifetime peak in each VM (MiB) |
|---|---:|---:|
| Kykeon, default | 327.3 / 331.8 | 800.1 / 798.9 |
| Kykeon, 64 KiB trim threshold | 328.2 / 328.8 | 792.4 / 798.3 |
| Apple Container, default | 203.6 / 203.4 | 704.5 / 704.8 |
| Apple Container, 64 KiB trim threshold | 203.3 / 203.9 | 706.0 / 704.5 |

The threshold produced opposite timing effects in the two Kykeon VMs. [Per-launch measurements](trim.csv)

## A guest regression test

The stock mapping policy lowers the logical program break but keeps the mapped upper bound after a page-crossing shrink. An arm64 static executable grew its heap, dirtied a byte per page, shrank it, then grew it back. All 512 released-page markers survived on stock Kykeon. All 512 were cleared on Apple Container and with the experimental Soma change. The change removes complete pages above the rounded new break and lowers the mapped upper bound. The existing growth path reserves the pages again on demand. The updated Soma properties check the removal range, update order and the contained request case. [Policy and properties](shrink.patch)

Build the [regression test](regrow.c) with `zig cc -target aarch64-linux-musl -O2 -static regrow.c -o regrow` and run it inside each guest. It checks for zero bytes after regrowth and a preserved marker below the new break. Exit zero indicates both conditions passed.

## Repeated Chromium startup with the policy change

Three series tested the original kernel, the extracted Soma change and Apple Container over 64 verified launches per VM. The first series overlapped development activity on the host, including a diagnostic build. The table reports the following two series, which used opposite run orders. Each timing is the median of launches 2–64 in one VM. Footprint is the host VM process lifetime peak through the final launch.

| Guest | Warm startup (ms) | Peak footprint (MiB) |
|---|---:|---:|
| Original Kykeon | 352.2 / 351.6 | 1,013.6 / 1,017.9 |
| Kykeon with page release | 352.2 / 351.3 | 972.4 / 989.7 |
| Apple Container | 203.6 / 203.9 | 782.2 / 783.7 |

All 576 DOM and exit checks passed across the three series. The two quiet series show essentially equal startup times for the two Kykeon builds. [All per-launch measurements, with series 0 retained](sustained.csv)

A second kernel instrumented the extracted policy at the point where a brk request returns a page-removal action. The regression test recorded two releases. Chromium recorded zero in 16 default launches, 16 launches with the glibc trim threshold set, and a separate 64-launch default run. All 96 instrumented calculator launches passed. The lower peak observed with the candidate therefore cannot be attributed to brk returning pages on this workload. [Recorded releases](releases.csv)
