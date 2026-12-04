# Checking for zero before consulting archive provenance

The previous archive search mostly found all-zero pages. This experiment checks an eligible writable low page's eight-word sample earlier. If the sample is zero, it checks the full page and uses the existing immutable zero frame on a match. Other pages retain the original archive comparison and reuse the already computed sample if they reach interning. The control and candidate use the same binary with a different mode word. [Experimental change](zero.patch).

In two persistent VMs running 16 headless launches each, 407,710 of 799,040 early checks and 406,845 of 798,184 found a zero page. The four existing guest runtime and ELF checks passed.

| One vCPU, 4 GiB | Control | Early zero check | Apple Container |
|---|---:|---:|---:|
| Warm headless, ms | 347.8 | 346.7 | 204.2 |
| Persistent peak, MiB | 1,022.2 | 1,022.8 | 705.1 |
| Fresh headless, ms | 370.3 | 376.4 | 330.3 |
| Fresh headless peak, MiB | 568.0 | 568.5 | 961.5 |
| Fresh headful, ms | 365.5 | 381.7 | 327.3 |
| Fresh headful peak, MiB | 618.2 | 616.1 | 990.4 |

Warm times are medians across launches 2–16. Persistent peaks are medians of the two VM process lifetime peaks. The fresh batch used six VMs per cell, one per platform ordering, with browser files preloaded on Apple. Moving the zero check earlier produced no consistent improvement. [Fresh measurements](fresh.csv) and [persistent launches](persistent.csv).
