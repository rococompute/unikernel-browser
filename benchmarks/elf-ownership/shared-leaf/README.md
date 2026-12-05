# Publishing a shared file page

The original shared-page mapper requests a potentially destructive page-table walk for every publication. A [candidate](publish.patch) first looks up the final entry without allocating a table. An identical entry can return immediately. A zero entry in an existing table takes the same first-publication path used by the private-page mapper. Missing tables and existing different entries go through the original invalidating walk. The original address, alignment and backing-range checks precede both paths.

Two instrumented candidate VMs classified calls while the edited root still had cached translations. Across the 30 warm launches the medians were 1,425.5 publications into zero entries, 168 exact matches, 60 missing leaf tables and zero other existing entries. The counts describe requests while the candidate retains the root. Avoiding a flush on one request can keep subsequent requests eligible for counting. [Per-launch entry counts](entries.csv)

## Experimental ownership kernel

Two VMs per configuration ran 64 verified headless calculators with fresh profiles. In each pair the second batch reversed the order. The candidate measured 348.7 / 351.1 ms per warm launch and peaked at 1,008.0 / 983.7 MiB. The original measured 348.1 / 354.4 ms and peaked at 990.1 / 999.8 MiB. Apple measured 203.5 / 203.6 ms and peaked at 782.0 / 782.5 MiB. The changes in warm time and memory varied in direction. [Sustained runs](sustained.csv)

For headful startup, fresh VMs launched Xvfb and Chromium, and the guest timer stopped after verifying the calculator digits. The peak includes the host VM process through teardown. Four runs per configuration gave medians of 349.8 ms and 598.1 MiB for the candidate, 570.9 ms and 638.4 MiB for stock, 714.1 ms and 687.5 MiB for Apple with a fresh guest cache, and 326.0 ms and 990.3 MiB for preloaded Apple. Stock varied from 368.8 to 1,143.8 ms in this small batch. [Initial frames](frames.csv)

Eight more VMs per configuration compared the candidate with stock, a byte-identical rebuild of stock, and preloaded Apple. Their respective medians were 340.9, 378.1, 369.7 and 335.5 ms. Peaks were 600.1, 616.8, 611.1 and 990.1 MiB. The runtime probe, wait test, both executable-text probes and all seven shared-file lifetime checks passed on the candidate. [Rotated frame comparison](frame-repeat.csv)

## Standard browser kernel

An unchanged rebuild matched the existing standard browser image byte for byte. Eight fresh VMs per configuration ran in rotated order, followed by the reversed orders. The guest measurement covers display startup through verification of both calculator digits. The Apple preloaded case reads the browser and display files inside Linux before timing.

| Fresh VM configuration | Verified frame | Peak host VM footprint |
|---|---:|---:|
| Original release | 366.1 ms | 623.5 MiB |
| Release with shared-page publication change | 357.1 ms | 619.8 MiB |
| Apple Container, fresh guest cache | 698.3 ms | 685.4 MiB |
| Apple Container, preloaded guest cache | 332.3 ms | 990.3 MiB |

A separate batch alternated the two release builds across 16 pairs. A macOS vmnet startup stalled before the first VM booted, so both arms of this batch used an isolated Ethernet socket and static guest IPv4. The original measured 367.4 ms and 626.4 MiB, and the candidate measured 351.9 ms and 625.1 MiB. The median **paired** differences were −9.5 ms and −5.4 MiB. Each metric improved in ten of the sixteen pairs. All 64 frames across the two release batches passed. The source change is in the standard shared-file page mapper. [Four-way release comparison](release-frames.csv) and [isolated-network pairs](release-offline.csv)

Both standard builds completed one headless calculator and failed on the second process in the same guest. Each logged an out-of-memory error allocating the ET_DYN image and returned driver status 126. The repeated-start numbers above require the experimental ELF-ownership kernel. This page-table change does not address executable image lifetime.

The standard build command regenerated and linked the final source. Every loadable ELF segment matched the timed release candidate. The rebuilt default passed the headless DOM check, the verified headful frame, all four runtime probes, the private-library check and all seven shared-file lifetime checks.
