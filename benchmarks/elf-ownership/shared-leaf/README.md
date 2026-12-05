# Publishing a shared file page

The original shared-page mapper requests a potentially destructive page-table walk for every publication. A [candidate](publish.patch) first looks up the final entry without allocating a table. An identical entry can return immediately. A zero entry in an existing table takes the same first-publication path used by the private-page mapper. Missing tables and existing different entries go through the original invalidating walk. The original address, alignment and backing-range checks precede both paths.

Two instrumented candidate VMs classified calls while the edited root still had cached translations. Across the 30 warm launches the medians were 1,425.5 publications into zero entries, 168 exact matches, 60 missing leaf tables and zero other existing entries. The counts describe requests while the candidate retains the root. Avoiding a flush on one request can keep subsequent requests eligible for counting. [Per-launch entry counts](entries.csv)

## Experimental ownership kernel

Two VMs per configuration ran 64 verified headless calculators with fresh profiles. In each pair the second batch reversed the order. The candidate measured 348.7 / 351.1 ms per warm launch and peaked at 1,008.0 / 983.7 MiB. The original measured 348.1 / 354.4 ms and peaked at 990.1 / 999.8 MiB. Apple measured 203.5 / 203.6 ms and peaked at 782.0 / 782.5 MiB. The changes in warm time and memory varied in direction. [Sustained runs](sustained.csv)

For headful startup, fresh VMs launched Xvfb and Chromium, and the guest timer stopped after verifying the calculator digits. The peak includes the host VM process through teardown. Four runs per configuration gave medians of 349.8 ms and 598.1 MiB for the candidate, 570.9 ms and 638.4 MiB for stock, 714.1 ms and 687.5 MiB for Apple with a fresh guest cache, and 326.0 ms and 990.3 MiB for preloaded Apple. Stock varied from 368.8 to 1,143.8 ms in this small batch. [Initial frames](frames.csv)

Eight more VMs per configuration compared the candidate with stock, a byte-identical rebuild of stock, and preloaded Apple. Their respective medians were 340.9, 378.1, 369.7 and 335.5 ms. Peaks were 600.1, 616.8, 611.1 and 990.1 MiB. The runtime probe, wait test, both executable-text probes and all seven shared-file lifetime checks passed on the candidate. [Rotated frame comparison](frame-repeat.csv)
