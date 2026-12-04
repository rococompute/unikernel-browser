# Mapping immutable ELF bytes directly through HVF

The experimental tender maps 16 KiB-aligned archive pages read/execute at the private guest physical destination. A write fault restores a private page. Checked host buffers materialize any intersecting aliases before access. When the guest clears a range, the tender reinstalls the original backing in runs for fully overwritten pages. It preserves contents at partial edges. With the experiment enabled, the tender uses synchronous network hypercalls so its network worker cannot retain a buffer across a backing change.

Build the ownership guest with `python3 benchmarks/elf-ownership/build-experiment.py --archive-alias` and the tender with `scripts/build-tender --archive-alias`. The tender patch was tested against solo5-mac commit `a6146fb`. The release build uses neither overlay. The guest checks a private experimental feature bit, and falls back to copying when source and destination cannot share aligned pages. The test archive uses 16 KiB-aligned data offsets for regular members of 64 KiB or more. The experiment requires the immutable archive view and `HVT_ELF_COPY=lazy` in the tender environment. It targets the single-vCPU macOS HVF backend.

## Fresh launches

The final comparison used all six platform orders, a fresh one-vCPU, 4 GiB VM in each case, and the same calculator JavaScript or Xvfb frame check. Apple preloaded its guest files before the timer. Footprint is the median VM process lifetime peak.

| Platform | JavaScript ms | JavaScript MiB | First frame ms | First frame MiB |
|---|---:|---:|---:|---:|
| Shipping Kykeon | 359.1 | 567.4 | 414.1 | 645.8 |
| Archive alias, synchronous networking | 356.1 | 432.6 | 521.0 | 486.2 |
| Apple Container, preloaded | 318.8 | 961.5 | 315.2 | 990.5 |

An earlier 12-trial holdout with the ordinary net ring also reduced the first-launch footprint on both workloads. Headful timings varied widely across batches. The candidate lost the headful timing comparison in both holdouts. [Individual launches and alias counters](fresh.csv)

## Sixteen launches in one VM

Each trial checked 16 DOM results and exit codes using fresh browser profiles in one VM. Two VMs per mode ran in opposite orders. Below, each time is the mean of launches 2–16 in one VM. Peaks cover all 16 launches. The Apple control in the zero, sync and trim batches started with a fresh guest file cache. Its later launches used the warmed guest cache.

| Mode and batch | Time per VM, ms | Peak per VM, MiB |
|---|---:|---:|
| Ordinary copying, alias batch | 344.7 / 345.2 | 1,021 / 1,023 |
| Archive alias, alias batch | 376.5 / 376.5 | 1,077 / 1,075 |
| Discard fully cleared aliases, zero batch | 368.5 / 368.6 | 931 / 933 |
| Discard with synchronous networking, sync batch | 371.0 / 372.9 | 944 / 929 |
| Apple Container, sync batch | 214.4 / 213.4 | 705 / 705 |

In the first zero-batch VM, 111,703 complete pages were discarded without copying their original contents. Checked host accesses materialized 2,003 pages, down from 113,635 in the first alias-batch VM. A further test using MADV_ZERO on the shadow RAM immediately after registering each alias produced peaks of 935 and 928 MiB. This overlapped the synchronous control. [All persistent trials](persistent.csv)

The private-library fixture verified reads, pipe transfer, write promotion, fork, fixed file replacement and anonymous replacement across partial host pages. The anonymous replacement discarded 63 whole pages and triggered two boundary materializations. All replacement bytes read zero and both neighboring 4 KiB ranges retained their original content. [Fixture](../../../tests/private-library.c)
