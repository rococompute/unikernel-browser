# Copying guest memory and comparing fork snapshots

The control used 4 KiB-aligned distribution library segments and a 1,280-trap first child turn. The rebuilt control had byte-identical release and ownership images to the [previous study](../README.md). Each candidate changed one primitive. Each browser comparison used 12 timing and six separately observed footprint rounds in fresh VMs, with all six platform orders per block. Each repeated-launch series used three VMs per configuration and 16 new headless browser processes per VM. Timing and instruction figures for warm startup are medians across the three per-VM means on launches 2–16. All 504 browser launches verified the calculator DOM or its visible frame.

## Streamlined 64-byte copy

The kernel normally advances source and destination pointers separately after each 64-byte copy and sends the tail to the guest libc. An experimental AArch64 routine used post-indexed addresses for the same four SIMD transfers and copied the tail directly. A guarded native test checked the returned pointer, every copied byte and the surrounding destination for 20,736 cases, including empty copies and transfers against inaccessible pages. The guest passed runtime, wait, static exec and PIE exec checks. [Copy routine](copy.S) and [guarded byte test](check-copy.c)

Four Kykeon VMs ran both routines in the same static guest executable. Each size and access pattern produced 16 observations per routine, each moving 64 MiB and checking the destination. Reusing the same 128 KiB region took a median 0.670 ms on control and 0.635 ms on the candidate. Rotating the same transfer through a 32 MiB working set took 1.173 and 1.168 ms. The rotating 4 KiB, 1 MiB and 16 MiB cases also changed by less than 1%. [Probe](copy-benchmark.c) and [all 256 observations](copy-benchmark.csv)

| Browser metric | Control | New copy loop | Apple |
|---|---:|---:|---:|
| Fresh DOM, ms | 393.8 | 394.5 | 339.9 |
| Fresh verified frame, ms | 375.1 | 399.2 | 346.9 |
| Fresh frame peak, MiB | 617.7 | 622.8 | 989.9 |
| Warm DOM, ms | 368.8 | 368.4 | 230.5 |
| Warm instructions, billions | 3.632 | 3.620 | 1.774 |
| Peak after launch 16, MiB | 679.1 | 676.0 | 704.4 |

Local compilation overlapped part of the fresh comparison. The warm series had finished by then. The elapsed-time difference across warm VMs was small and the fresh frame median was worse. [Fresh runs](copy-fresh.csv) and [repeated launches](copy-repeated.csv)

## Comparing 256 bytes per iteration

The kernel checks whether a private page still matches an immutable archive page before sharing it during fork. Of 366 earlier warm samples in the combined kernel's snapshot-run function, 117 landed on one SIMD load in the inlined equality loop. The experimental change grouped 32 machine words per mismatch check, up from eight. Both algorithms compared the entire 4 KiB page before reporting equality. A guarded native check covered 65,536 single-byte changes across source and destination alignments. Guest runtime, wait and both exec probes passed. [Comparison patch](page-equality.patch) and [guarded equality check](check-equality.c)

Across four guest VMs, 16,384 comparisons of equal pages took a median 1.160 ms for each routine. With every first byte different, the larger groups took 0.093 ms versus 0.036 ms. With every fourth page different at its first byte, they took 1.016 versus 1.047 ms. [Guest probe](equality-benchmark.c), [both compared functions](comparisons.c) and [all 128 observations](equality-benchmark.csv)

The control and larger-group candidate took 404.5 and 401.1 ms for the fresh DOM and 402.5 and 404.6 ms for the frame. Apple took 357.2 and 362.1 ms respectively. The candidate retired fewer instructions in all three warm VMs. Its mean warm startup times ranged from 377.3 to 383.3 ms versus 381.1 to 382.1 ms for control and 231.5 to 237.4 ms on Apple. Peak memory improved in two of the three Kykeon pairs. [Fresh results](equality-fresh.csv) and [repeated launches](equality-repeated.csv)
