# Repeated validation of free memory ranges

Kykeon checks that the allocator's list of free ranges is sorted, disjoint and contains positive-length ranges before cutting out an address interval. The cut preserves that ordering by dropping covered ranges or clipping the two boundary ranges. The experimental kernel keeps a weak reference to the previous successful cut's result. When the next input is that exact immutable list, it skips the ordering check. Every other input follows the existing validation and fallback rules. The weak reference lets the collector reclaim old lists. [Generated-runtime experiment](cache.patch)

Two diagnostic VMs checked the ordering of each eligible input and result during four launches per VM. At the fourth launch, 922 and 914 cuts took the previous result as input. Across those hits, the validator traversed 29,486 and 26,542 ranges respectively. Cache misses still required 13,895 and 12,657 range visits. All eight browser launches verified their output. A separate native OCaml test compared the complete retained and removed lists against the original general cut for 100,000 operations. Inputs included overlapping, unsorted and zero-length ranges, extreme integers, repeated cuts and forced major collections. [Per-launch counts](checks.csv) and [differential test](check.ml) and [local test runner](check.py)

A 64-launch diagnostic showed that the number of cuts stayed nearly constant while each ordering check visited more ranges. At launches 2, 16 and 64, repeat inputs accounted for 10,301, 94,835 and 217,520 range visits respectively. Successful cache hits at these points numbered 920, 919 and 916. All 64 processes verified their output. Timings from this instrumented kernel are excluded from the browser comparison. [Counts by launch](sustained-checks.csv)

Three VMs per configuration ran 16 fresh-profile headless browsers without counters or validation probes. All 144 launches verified the DOM and a successful exit. Warm time is the median of the three VM means over launches 2–16. Memory is the median of the lifetime peaks at launch 16. The cache passed guest runtime, wait, static executable and PIE executable checks. [Repeated measurements](repeated.csv)

| Configuration | Warm startup (ms) | Peak at launch 16 (MiB) |
|---|---:|---:|
| Kykeon control | 318.59 | 747.39 |
| Kykeon cached ordering | 319.17 | 750.21 |
| Apple container | 215.31 | 704.00 |

Two additional VMs per configuration ran 64 fresh Chromium processes each, reversing configuration order in the second round. Over launches 49–64 the cache reduced the per-launch mean instruction count by approximately 33 million in each pair. Across launches 2–64 mean warm time improved by less than 1 ms in each pair. The change in peak memory reversed between rounds. All 384 launches passed. [Sustained browser measurements](sustained.csv)

| Configuration | Warm launch per VM (ms) | Peak at launch 64 (MiB) |
|---|---:|---:|
| Kykeon control | 328.77 / 328.15 | 936.39 / 954.97 |
| Kykeon cached ordering | 328.36 / 327.54 | 955.66 / 937.61 |
| Apple container | 207.53 / 207.69 | 781.80 / 782.05 |

Fresh single-launch trials used six timing rounds and six separate footprint rounds for each workload, rotating all six platform orders in each batch. All 72 launches verified the DOM or visible digits. [Fresh measurements](fresh.csv)

| Configuration | Headless (ms) | Visible frame (ms) | Headless peak (MiB) | Frame peak (MiB) |
|---|---:|---:|---:|---:|
| Kykeon control | 354.35 | 370.43 | 549.44 | 601.98 |
| Kykeon cached ordering | 355.45 | 364.91 | 549.72 | 587.69 |
| Apple container | 329.17 | 324.17 | 961.95 | 990.23 |
