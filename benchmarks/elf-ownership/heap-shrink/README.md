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
