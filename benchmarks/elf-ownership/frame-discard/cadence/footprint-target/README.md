# Choosing when to discard idle browser memory

Each VM ran Chromium sequentially with a fresh profile for every launch, verifying the calculator DOM and successful browser exit. Both platforms used one vCPU and 4 GiB. The Kykeon control uses the ownership kernel, indexed waits, best-fit placement, shared backing lifetime, heap-growth collection, idle low-memory discard, timer sweep and 4 KiB-aligned distribution libraries. These trials sweep the guest's low-memory free ranges. The private-frame pool has no extra sweep. Warm times are means over launches after the first in each VM. Peak is the macOS VM process lifetime maximum. The footprint at browser exit is a separate point-in-time measurement.

## Discarding earlier in VM life

The control offers free ranges after every sixteenth successful wait by the guest's init process. Two variants also offer them after the first wait or the first four waits. The three kernel binaries have the same executable layout and differ only in the initial wait count, stored in a read-only configuration word. Four order-balanced VMs per configuration each completed 16 launches. A short tender build for the next experiment overlapped part of this first comparison. Table entries are medians across VMs. [Launches](early-launches.csv), [VM summaries](early-vms.csv) and [verified discard passes](early-passes.csv)

| Extra sweeps | Warm launch (ms) | Host task faults per warm launch | Live footprint at first exit (MiB) | Peak through launch 16 (MiB) |
|---|---:|---:|---:|---:|
| None | 318.02 | 3,398 | 547.6 | 756.3 |
| First wait | 319.12 | 4,376 | 301.4 | 741.2 |
| First four waits | 322.11 | 7,602 | 300.6 | 718.5 |
| Apple | 215.84 | 962 | 674.0 | 704.0 |

One early sweep lowered the first exit's footprint by about 246 MiB. By launch 16 the lifetime peak difference was only 15 MiB. The subsequent launches had to back some discarded pages again. Four early sweeps lowered peak another 23 MiB while raising host faults and elapsed time. The two Kykeon configurations with extra sweeps reached a median exit footprint of 420–424 MiB after the scheduled sixteenth-wait sweep.

## Checking the host footprint before returning a range

A second experiment offered eligible free low-memory ranges on every successful init wait. The macOS tender checked its own current physical footprint before unmapping an eligible range. If it was below the configured target, the tender declined that range and the guest kept its normal dirty-range accounting. Accepted requests used the ordinary discard path and permission checks. A failed footprint query fell back to normal discard. The zero-target control used the same tender binary and skipped the footprint query. The experiment adds the linked host patch after idle-discard-tender.patch in the macOS runner build. Its BROWSER_DISCARD_TARGET_MIB environment variable selects 0, 480 or 560. The existing guest build option --low-discard-interval 1 selects low-range offers at every successful init wait. This target applies while the guest is releasing free memory. It places no limit on active browser memory. [Tender experiment](host-target.patch)

Each configuration ran four fresh VMs in balanced order, 16 launches per VM. The target column gives the threshold checked at each offer. The measured peak column covers the entire process lifetime, including active launches. All 256 launches passed. [Launches](target-launches.csv), [VM summaries](target-vms.csv) and [discard accounting](target-passes.csv)

| Target | Warm launch (ms) | Host task faults per warm launch | Host system CPU (ms) | Peak (MiB) | Footprint at exit 16 (MiB) |
|---|---:|---:|---:|---:|---:|
| Unconditional discard | 337.52 | 19,521 | 17.60 | 629.35 | 374.72 |
| 480 MiB | 328.13 | 12,356 | 13.69 | 671.53 | 479.32 |
| 560 MiB | 323.07 | 7,783 | 11.16 | 684.26 | 552.81 |
| Apple | 213.74 | 968 | 13.93 | 704.10 | 704.10 |

The 560 MiB policy used about 55 MiB more peak memory than unconditional discard while saving 14.45 ms per warm launch. It still peaked about 20 MiB below Apple in this 16-launch trial. The accompanying reduction in host faults and host system CPU explains part of the time difference.

A reuse check forked 16 children per VM. Each verified every byte of a newly mapped 16 MiB region was zero, wrote and read every byte, and exited. The parent checked its 2 MiB live mapping after every wait. All three configurations passed. The tender accepted 16 of 16 eligible requests at zero target, 15 of 16 at 96 MiB and zero of 16 at 900 MiB. All footprint queries succeeded. Across the 16-launch browser VMs, the 560 MiB policy declined a median of 58% of offers and spent a median of 13.9 ms inside all discard passes combined. The unconditional policy spent 43.1 ms there. [Probe](../../churn.c) and [results](churn.csv)

## Sixty-four launches

Two more VMs per configuration ran 64 sequential fresh-profile browsers and retained their profiles. The second round reversed the order. All 640 launches verified the DOM and exit. Every Kykeon arm used the same target-capable tender. The regular arm offered free ranges every sixteenth wait. The other three Kykeon arms offered them every wait. Values below are medians across the two VMs, with per-VM warm means over launches 2–64. [Individual launches](sustained-launches.csv), [VM summaries](sustained-vms.csv) and [discard accounting](sustained-passes.csv)

| Policy | Warm launch (ms) | Host task faults per warm launch | Peak through launch 64 (MiB) | Live footprint at exit 64 (MiB) |
|---|---:|---:|---:|---:|
| Regular | 334.77 | 3,858 | 922.19 | 638.36 |
| Unconditional discard | 359.66 | 19,187 | 866.92 | 620.34 |
| 480 MiB | 358.46 | 16,819 | 868.98 | 613.88 |
| 560 MiB | 350.90 | 14,454 | 880.05 | 623.21 |
| Apple | 214.63 | 912 | 782.07 | 782.07 |

In both 560 MiB VMs, the peak exceeded the corresponding Apple VM at every checkpoint from launch 22 or 23 onward. Both Kykeon VMs finished above the 560 MiB target even after offering their free low ranges. In the first VM the mean host fault count rose from 7,688 over launches 2–16 to 18,873 over launches 49–64. The unconditional comparison in the same round recorded 19,514 and 18,922 respectively. Across all 64 launches the 560 MiB policy declined just 1,307 of 7,873 offers and 1,064 of 7,920 in the two VMs (17% and 13%). A host-footprint check can save remapping while the VM has enough free backing to return. Its advantage shrinks as the surviving footprint grows.

## Reducing callback overhead at the 560 MiB setting

The OCaml effect runtime normally calls an unknown function with a value and then unit. The callback experiment invokes it with the value first and applies the returned function to unit separately, using Sys.opaque_identity to preserve that split in the compiled code. It changes the invoke worker and the step functions in two loops. The kernel passed the runtime, wait, static exec and PIE exec checks. The control and candidate used the same 560 MiB host policy, and the benchmark also included regular sixteen-wait discard and Apple. [Exact worker change](worker-calls.patch) and [earlier worker measurements](../../../warm-cpu/effect-workers/README.md)

Four VMs per configuration completed all 256 launches. With the 560 MiB policy fixed, the changed workers shortened mean warm startup in all four pairs by 1.62–2.01 ms and saved 59–71 million retired VM instructions per launch. Peak changed in opposite directions across pairs. Relative to the regular policy in the same batch, the combined change used 23 MiB less median peak memory and took 3.58 ms longer. [Individual launches](workers-launches.csv), [VM summaries](workers-vms.csv) and [discard accounting](workers-passes.csv)

| Configuration | Warm launch (ms) | VM retired instructions (billions) | Peak (MiB) |
|---|---:|---:|---:|
| Regular discard | 326.74 | 3.419 | 710.13 |
| 560 MiB target | 332.14 | 3.466 | 686.48 |
| 560 MiB target and separate callback applications | 330.32 | 3.399 | 687.13 |
| Apple | 219.26 | 1.781 | 704.33 |
