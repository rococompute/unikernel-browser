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

## Reusing bytes already in the mapping destination

An ownership-kernel candidate compared 4 KiB destination pages with immutable archive source bytes on reads of at least 64 KiB. It first checked selected bytes, compared all bytes on a sample match, then skipped the verified equal pages and copied consecutive changed pages together. Three modes in one binary selected ordinary memcpy, comparison, or comparison with counters. Six fresh VMs per mode and workload checked the DOM or Xvfb frame. Two additional VMs per mode each ran 16 calculator processes.

Every equal page was entirely zero. Headless had 3,677 equal pages out of 57,774 examined per fresh VM. Headful had 4,037 out of 65,451. Each 16-launch series had 58,817 equal pages out of 794,184 examined, including zero matching pages with any nonzero source byte. This counts eligible pages as often as the browser mapped them. The results concern bytes found in reusable destination RAM and do not measure sharing between different virtual mappings. [Page counts](reuse-pages.csv)

Fresh headless medians were 388.65 ms for ordinary copying and 390.95 ms with comparison. Headful medians were 415.10 and 416.10 ms. In the two persistent VMs, mean times across launches 2–16 were 366.6 and 357.7 ms for the control, and 362.5 and 364.6 ms with comparison. VM lifetime peaks increased from 1,016.4 and 1,021.0 MiB to 1,018.9 and 1,021.4 MiB. All 132 launches passed. Comparing destination bytes does not recover enough reusable library content to justify the extra reads. [Fresh measurements](reuse-fresh.csv) and [persistent measurements](reuse-persistent.csv).

The experimental patch applies to the generated ownership build tree before linking. The feature word between 0x12b7de55 and 0x6bad9743 selects the control at zero, the candidate at one and counters at two. [Guest patch](reuse-contents.patch)

## Replacing one fixed library mapping

A static arm64 process opened an existing shared library, reserved an address, and ran nine fixed private read/execute mappings of the same file at that address. Each round timed mmap, sampled zero pages, every sixteenth page, or every page, then timed munmap. After those timings the process checked the sums against independent pread calls. Apple Container preloaded the file into the Linux page cache. Each platform ran three fresh VMs per library and stride. All 486 mappings passed across libc, GIO and GnuTLS. The probe executes no library code.

For GIO, the medians below are in microseconds. The first group uses the first mapping in each VM. The repeated group pools the next eight mappings from each VM.

| Platform | Mapping | Sample | mmap | Reads | munmap |
|---|---|---|---:|---:|---:|
| Kykeon | First | None | 405.25 | 0.04 | 7.92 |
| Apple | First | None | 1.42 | 0.00 | 0.79 |
| Kykeon | First | Every page | 417.17 | 2.29 | 8.04 |
| Apple | First | Every page | 1.04 | 202.17 | 46.88 |
| Kykeon | Repeated | None | 72.06 | 0.04 | 4.31 |
| Apple | Repeated | None | 0.38 | 0.00 | 0.56 |
| Kykeon | Repeated | Every page | 72.33 | 0.46 | 4.54 |
| Apple | Repeated | Every page | 0.79 | 31.33 | 15.65 |

The read loop cost Kykeon under 3 microseconds even on the first mapping. Apple deferred work until access and also incurred a higher unmap cost after touching pages. Including all three operations, eagerly touching each page narrowed the gap while leaving Kykeon slower for this file. [Probe](fixed-map.c) and [individual timings](fixed-map.csv).

## Startup on the shipping Soma guest

Six fresh VMs per platform and workload ran all six platform orders on the Apple M4 Pro. Each VM had one vCPU and a 4 GiB ceiling. The headless timer covers launching Chromium through DOM output and exit, with a check for the calculator result of 42. The headful timer ends at the Xvfb frame. Neither timer includes VM boot or the explicit Apple preload. Peak physical footprint covers the VM process lifetime, including preload. File caches on the Mac were allowed to remain warm.

| Platform | Headless median ms | Headless peak MiB | Headful median ms | Headful peak MiB |
|---|---:|---:|---:|---:|
| Shipping Kykeon | 367.3 | 568.1 | 366.1 | 626.8 |
| Apple Container, fresh guest file cache | 732.7 | 672.0 | 707.4 | 687.1 |
| Apple Container, preloaded guest files | 337.4 | 961.9 | 333.3 | 990.3 |

Each footprint entry is the median of the six VM lifetime peaks. These are first launches in each VM. [Individual shipping measurements](shipping-startup.csv)

## Reserving an untouched free list

A Soma candidate returns the original list when it is ordered and every interval lies outside the reservation. Its general equivalence lemma proves the same result as cutting the list. Across twelve fresh VMs per workload and implementation, headless median startup went from 416.9 to 419.5 ms and headful from 389.5 to 382.3 ms. Four additional instrumented trials per configuration found the same median number of calls returning a physically identical nonempty list before and after. The headless median time spent in the reservation function was under 2 ms in both. The release retains its existing policy. [Policy and proof](reserve-fast.patch), [browser measurements](reserve-fresh.csv), [instrumented trials](reserve-meter.csv).

## Deferring ELF archive copying on the host

A diagnostic tender protected the aligned interior of eligible private ELF copies. It materialized each 16 KiB page on a guest CPU fault or a checked host buffer access. Six fresh VMs per mode and workload compared ordinary guest copying, eager host copying and deferred host copying with the same ownership guest image. All 36 launches passed. Headless left 1,755 of 8,888 registered pages pending at exit, and headful left a median of 3,671 of 10,694. Despite the unused pages, deferred copying raised median headless startup from 369.0 to 380.2 ms and peak physical footprint from 568.7 to 653.5 MiB. Headful moved from 367.8 to 384.2 ms and from 608.2 to 658.8 MiB. The diagnostic used offline fixtures. Direct host access through the network ring was outside the test. [Per-trial timings, footprints and fault counts](elf-demand.csv).

## Library loading across the Chromium process tree

In four fresh calculator launches per platform, the audit DSO read each process's command line at preinit and logged the object paths saved by its open callbacks. The browser, both zygotes and the network service reported the same ordered sequence of 82 objects in all eight launches. Each crash handler reported eight. The median first-to-last open intervals in milliseconds were as follows. Overlapping intervals can include time spent waiting to run on the single vCPU, so summing them would overstate any recoverable wall time. [Process measurements](process-load.csv)

| Process | Kykeon release | Preloaded Apple |
|---|---:|---:|
| Main browser | 12.24 | 1.32 |
| Zygote with --no-zygote-sandbox | 10.80 | 0.90 |
| Other zygote | 9.26 | 0.85 |
| Network service | 11.56 | 0.92 |

Six more interleaved rounds compared the shipping kernel and the older shared-file prototype at commit `09f1684` using identical 16 KiB-aligned archives. The prototype targets large read-only MAP_SHARED mappings. The comparison includes other differences between those kernel versions. The main browser's median open interval was 11.40 ms on release and 11.41 ms on the prototype. The two zygotes and network service all took longer on the prototype. [Aligned archive process measurements](process-shared-stages.csv)

| Uninstrumented workload | Release ms / peak MiB | Prototype ms / peak MiB | Preloaded Apple ms / peak MiB |
|---|---:|---:|---:|
| Verified calculator DOM | 404.6 / 567.0 | 360.8 / 542.8 | 365.7 / 961.6 |
| Verified calculator frame | 396.5 / 632.7 | 486.1 / 614.9 | 363.8 / 991.4 |

Each table entry gives separate medians for elapsed time and host VM physical footprint. All six permutations of platform order were used. The visible frame took 122.3 ms longer on the prototype than on Apple. [Startup and footprint samples](process-shared.csv)

## Shared-library segment alignment

Reducing the experimental libraries' alignment from 64 KiB to 4 KiB removed 79 memory reservations and 158 unmaps in a Chromium version launch. Across 64 launches it reduced Kykeon’s warm CPU work, startup time and peak memory. Fresh visible startup regressed. [Experiment, reproduction script and measurements](segment-alignment/README.md)
