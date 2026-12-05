# High-address frame release during Chromium startup

Two Kykeon VMs recorded the high-address advice argument and length for every call that reached the mapping policy. Across 30 warm calculator launches, the median launch issued 366.5 high-address MADV_DONTNEED requests totalling 60.9 GiB of virtual ranges. Each VM launched Chromium 16 times with fresh profiles and checked the DOM and exit status. Neither VM entered the low-address handler that zeroes anonymous memory. Requested virtual bytes can cover untouched reservations and the same addresses repeatedly. [Advice counts and range sizes](advice.csv)

## Time spent releasing frames

Kykeon looks up individual pages for short ranges and filters the resident frame table for larger ranges. The OCaml experiment directly traversed the selected range or list, using the same operations to unmap a resident page, read the current spare list, recycle the frame and remove the page. Guest-clock measurements surrounded the synchronous release function, including its callbacks. They include releases from munmap and fixed mappings as well as memory advice. Each variant ran 16 launches in two VMs in opposite orders. The median total over launches 2–16 was 2.15 ms for the original and 1.41 ms for the direct traversal. [Generated-code experiment](direct.patch) and [per-launch timings](release-time.csv)

Six separate VMs ran 64 Chromium launches each with one vCPU and 4 GiB, without instrumentation. The second series reversed the order. Median warm startup in each VM was 347.5 / 352.4 ms for stock, 349.3 / 348.0 ms for the direct traversal and 203.4 / 200.6 ms for Apple Container. Lifetime peak host footprints were 1,002.4 / 990.3 MiB, 974.0 / 975.1 MiB and 782.5 / 782.1 MiB respectively. The targeted saving was under a millisecond per launch, and whole-browser timing changed in opposite directions. [Per-launch measurements](direct.csv)

The [guest test](discard.c) reserves 1 GiB, touches sixteen neighboring pages and one distant page, discards a short populated range and a large sparse range, then checks zero-fill and neighboring data before unmapping. Build with `zig cc -target aarch64-linux-musl -O2 -static discard.c -o discard`. Stock, direct traversal and Apple passed.

## How many pages were actually resident?

Two additional VMs tagged high-address advice at the call to the release provider, then counted successful-path page-unmap callbacks inside the synchronous release. Across 30 warm launches, the median launch requested 60.9 GiB and removed 1,756 resident 4 KiB frames (6.86 MiB). A median of 47 out of 363.5 requests found no resident frame. Sparse virtual ranges explain how the requested sizes can exceed guest RAM. Requests that discarded present pages still had to preserve neighboring mappings. [Per-launch request and removal counts](removed.csv)

## Checked Soma implementation

The [Soma change](release.patch) expresses each traversal as a native loop and verifies the order of the four effects that drop a frame. It applies after the browser's existing kernel-memory overlays. The full module verified and extracted, and the resulting guest passed the sparse discard check. In two fresh 64-launch VMs the candidate measured 358.1 / 353.5 ms and peaked at 984.5 / 977.2 MiB. Its paired controls measured 353.5 / 351.8 ms and peaked at 962.4 / 987.6 MiB. Apple measured 203.9 / 200.5 ms and peaked at 781.9 / 782.1 MiB. All 384 launches verified the calculator and clean exit. The candidate remains an experiment. [Per-launch timings and lifetime peaks](soma.csv)
