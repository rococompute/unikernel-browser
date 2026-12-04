# Dynamic linker callbacks during Chromium startup

A static parent timestamped exec and successful child exit. A glibc audit DSO used the AArch64 clock_gettime syscall to timestamp its callbacks in the primary process. The DSO requested no symbol-binding callbacks and printed its accumulated timestamps at la_preinit. Each workload ran in eight fresh one-vCPU, 4 GiB VMs per platform. All 32 Chromium invocations verified the version or calculator output. The Apple Container image preloaded its browser and libraries before timing.

| Headless calculator interval | Kykeon median, ms | Apple Container median, ms |
|---|---:|---:|
| Exec to first audit callback | 3.62 | 0.06 |
| First to last object-open callback | 13.26 | 1.23 |
| Last object-open to first consistent linker state | 7.73 | 7.29 |
| First consistent state to preinit | 0.59 | 0.94 |
| Exec to exit | 376.28 | 337.28 |

Both platforms reported 82 objects. Most of the measured difference before preinit occurred while the loader was discovering and mapping them. The last-open-to-consistent interval includes work the linker does after object discovery. Callback boundaries cannot isolate individual relocation instructions. The version-only workload gave a similar distribution. [Primary-executable timestamps](stages.csv)

In six additional version runs per platform, the DSO retained the path and timestamp at each open callback, then emitted the records at preinit. Median intervals preceding the libc, GnuTLS and GIO callbacks were 0.700, 0.581 and 0.586 ms on Kykeon, versus 0.010, 0.019 and 0.026 ms on Apple. An interval includes everything the loader did between callbacks. [Per-object intervals](objects.csv)

## Checking page residency

A separate binary took one of two paths, selected by changing a single 32-bit data word after linking. Both paths visited each readable executable file-backed segment in named shared objects and counted 4 KiB pages. The touch variant also read a byte per page. The scan used named objects with an ELF header and program-header table in their first page. It excluded the main executable, the vDSO, gaps and zero-fill tails. All runs counted 7,687 pages and both platforms produced checksum 61 when touching. Each of eight rounds shuffled both modes and platforms.

| Time spent inside the page scan | Count only, ms | Touch, ms |
|---|---:|---:|
| Kykeon | 0.143 | 0.176 |
| Apple Container, preloaded | 0.016 | 4.449 |

Preloading files in the Linux guest leaves work for the first process access. Kykeon had already paid much of that cost by the time its callbacks ran. Requiring the reads brought the median version timings to 25.80 ms on Kykeon and 15.65 ms on Apple. This is a diagnostic workload. The regular browser can leave unused pages untouched. [Page scan measurements](pages.csv)

Repeating the probe with all readable file-backed load segments selected 8,012 page visits and gave checksum 29 on both platforms. Kykeon's count and touch medians were 0.134 and 0.173 ms. Apple's were 0.018 and 4.183 ms. This variant selects PF_R in place of the PF_R and PF_X test in touch.patch. [Readable-segment trials](readable.csv)

Build audit.c with a Linux AArch64 glibc target as a position-independent object, then link it as a shared object with no default libraries. Set LD_AUDIT in the target process to its absolute path. For the per-object or scan variant, apply objects.patch or touch.patch respectively before compiling. The scan control has the 32-bit data sequence 0x371cd82b, 0, 0x17ab63d1 in little-endian order. Set the middle word to 1 for the touch variant.

## Preparing destinations for large archive copies

For immutable archive copies of at least 64 KiB, one guest wrote the source byte at each 16 KiB destination boundary before memcpy. Another issued a prefetch-for-write hint at each boundary. The control, touch and prefetch guests differed in one post-link data word. The holdout also included the release image. A separate diagnostic counted 361 eligible calls totaling 226.4 MiB headless and 420 totaling 256.5 MiB headful.

Six instrumented launches per workload and mode timed preparation and copying with the guest's 24 MHz counter. In headless mode, touching the destination first reduced median time in memcpy from 29.75 to 4.63 ms. Preparation took 23.32 ms. Together the phases took 28.04 ms versus 29.75 ms in the control. Headful totals were 30.42 and 32.20 ms. Most of the apparent copy saving came from moving first access to the preparation pass. [Per-phase ticks](copy-setup-cost.csv)

The initial 72 trials favored both candidates over their same-layout control. A 160-trial holdout rotated five modes and included the release and preloaded Apple. Prefetch took 381.35 ms headless versus 382.45 ms on the release, and 415.55 ms headful versus 380.10 ms. Boundary writes took 386.30 and 460.55 ms. Headful times varied substantially across runs. All fresh cases verified the DOM or frame. In 96 additional launches on the ELF ownership kernel, the candidates saved 1.5–2.1 ms in the per-VM means over launches 2–16. Neither reduced peak footprint in both repeats. The release keeps its existing archive copy. [Fresh trials](copy-setup.csv) and [persistent trials](copy-setup-persistent.csv).

Twelve fresh version runs per mode measured the 82-object opening span at 12.79 ms on the release, 12.68 ms in the same-layout control, 12.33 ms with boundary writes and 12.73 ms with hints. [Linker holdout](copy-setup-linker.csv).
