# Can a fork borrow matching bytes elsewhere in the root archive?

The control already compares eligible private pages with their recorded file origin and shares an immutable zero frame. The experiment indexes complete 4 KiB pages from regular files in the browser root archive. When the usual origin lookup fails, it tries offsets associated with an eight-word content sample. The child borrows an archive page only after comparing all 4,096 bytes with the current immutable block view. All offsets are hints, including when the benchmark uses a different disk. At most 16 distinct pages are indexed per bucket. The index contained 137,252 offsets and one bucket reached the cap.

In a separate 16-launch diagnostic VM, 794,409 lookups made 2,128,539 full-page comparison attempts. There were 403,205 matches. Of those, **403,093 were zero pages and 112 were nonzero**. All 112 nonzero pages lacked a recorded archive origin. This yields seven additional nonzero archive matches per launch. Matches count child mappings, so even this number can overstate the number of physical copies avoided. The result applies to full pages at file-relative page boundaries covered by the index. [Counters](persistent-counters.csv).

| One vCPU, 4 GiB | Warm headless time | Persistent VM peak | Fresh headless time | Fresh headful time |
|---|---:|---:|---:|---:|
| Kykeon control | 347.0 ms | 1,023.0 MiB | 375.6 ms | 425.3 ms |
| Archive index | 355.7 ms | 1,026.6 MiB | 383.6 ms | 359.6 ms |
| Apple Container | 200.6 ms | 705.2 MiB | 340.4 ms | 342.9 ms |

The control and candidate share the indexed executable layout. Warm timings use launches 2–16 in each of two VMs. The peak is the median of the two host process lifetime peaks. Fresh timings use six VMs per configuration and workload, balanced across execution order. Apple preloaded browser files in the fresh comparison. Each headless launch checked JavaScript output and exit status, and each headful trial checked the frame. A faster median in six headful trials did not carry over to headless startup or persistent memory. [Fresh trials](fresh.csv) and [persistent trials](persistent.csv).

The candidate passed the four existing runtime, wait and ELF checks. An additional static program exercised a three-generation fork and private writes. It passed on Apple but returned status 11 on both Kykeon images. The candidate recorded zero archive lookups in this check, which therefore provides no validation of its alternate mapping path. The failing stage within the child was not determined.

To reproduce the index, run `python3 make-index.py IMAGE.tar archive_content_index.h`. Place the header alongside the staged lx_stubs.c, apply the [experimental change](alternate-origin.patch) and set mode word 1 to enable lookup. The [classification variant](classify-matches.patch) also counts zero and nonzero matches. [Index generator](make-index.py).
