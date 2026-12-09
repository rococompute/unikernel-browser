# Integer and string hashing during browser startup

The OCaml runtime's generic hash walks compound values with a queue of up to 256 entries. A positive-count request for an immediate integer or a string finishes after the first value. A link-time wrapper routed integers to the runtime's integer mixing function and strings to its seeded string hash. Compound values and nonpositive counts went through the original implementation. The candidate used the same hash table storage, seeds and collision policy as control. [Experimental wrapper](leaf.c)

The local OCaml 5.5.2 test compared 205,040 results with the original hash, including extreme integers and seeds, nonpositive counts, empty and binary strings, varying limits and compound values. All results matched. To reproduce on the host, copy both files into a build directory, then run the commands below. The Kykeon guest used the link flag `-Wl,--wrap=caml_hash` and passed the runtime, wait, static exec and PIE exec tests. [Differential test](check.ml)

```sh
opam exec --switch=kykeon -- ocamlopt -ccopt -D__real_caml_hash=caml_hash leaf.c check.ml -o check
./check
```

Three one-vCPU, 4 GiB VMs per configuration ran 16 Chromium processes each. Every process used a fresh profile and verified the calculator DOM and successful exit. The table reports medians across VMs. Each VM contributed its mean time and instructions over launches 2–16 and its lifetime peak physical footprint at launch 16. The counts come from the host VM process. [All 144 launches](front-cpu.csv)

| Configuration | Warm startup (ms) | Instructions (billions) | Peak at launch 16 (MiB) |
|---|---:|---:|---:|
| Kykeon control | 310.52 | 3.413 | 749.69 |
| Kykeon hash shortcut | 308.97 | 3.403 | 745.16 |
| Apple container | 215.50 | 1.783 | 703.83 |

Another 72 fresh VMs ran six timing rounds and six separate peak footprint rounds per workload, rotating all platform orders. On headless Chromium, the shortcut's median within-round changes were −4.75 ms and −0.46 MiB. On the visible frame they were −0.47 ms and +6.21 MiB. All VMs verified the DOM or the visible digits. [Fresh VM measurements](fresh.csv)

Two instrumented VMs counted generic hash inputs while calling the original implementation. Across six warm launch intervals, medians were 341,286 immediate integers and 10,018 strings per interval. Every intercepted request in the eight launches had a positive count and one of those two input types. The intervals end at successful waits in the init driver and include its bookkeeping. In an earlier independent profile of the aligned control, 54 of 15,733 samples landed in the generic hash and three in the string mixer. Hashing was frequent but accounted for a small share of sampled execution. [Input counts](hash-counts.csv) and [earlier PC samples](../../child-start/aligned-pc-samples.csv.gz)

Two further VMs per configuration ran 64 launches each, reversing the platform order in round two. The candidate reduced peak memory in both rounds. Its average warm startup improved by 0.22 ms in the first and regressed by 1.31 ms in the second. The first Apple invocation stopped before starting Chromium because of a misspelled launcher option. After correcting that option, both complete Apple runs used the same launcher as the 16-launch series. All 384 measured launches passed. [Sustained measurements](sustained.csv)

| Configuration | Warm launch per VM (ms) | Peak at launch 64 (MiB) |
|---|---:|---:|
| Kykeon control | 325.38 / 325.91 | 971.49 / 958.97 |
| Kykeon hash shortcut | 325.16 / 327.22 | 930.31 / 956.24 |
| Apple container | 206.63 / 205.32 | 781.58 / 781.38 |
