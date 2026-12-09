# Peak footprint within a browser launch

The host sampled the Solo5 tender or Apple Virtualization VM process approximately every 4–6 ms. Driver output delimits each Chromium launch, including the parent's wait for exit. Chromium had to compute 42 with a fresh profile and exit successfully. The footprint at each sample is physical footprint on macOS. The separate process lifetime maximum includes peaks between samples. Only one VM ran at a time, with one vCPU and 4 GiB.

The default experimental policy sweeps free low memory on every sixteenth successful init wait and free private-frame chunks on every fourth. The --discard-interval option sets the same cadence for both pools. For example, build a guest that returns free backing on every successful init wait with:

```sh
scripts/build-tender --idle-discard
python3 benchmarks/elf-ownership/build-experiment.py --best-fit --shared-lookup \
  --shared-lifetime --collect-on-heap-growth --discard-interval 1 --indexed-wait --timer-sweep
```

The initial three-VM comparison used 16 browser launches per VM. With the regular policy the median peak through launch 16 was 799.5 MiB and warm startup was 344.1 ms. Sweeping both pools after each wait measured 681.3 MiB and 362.5 ms. Apple reached 704.9 MiB and 203.9 ms. The first sample attaining a launch's largest observed footprint typically occurred late: the median across VM medians was 95% of the observation interval for the regular policy and 97% for the every-wait policy. This records when host backing was charged, without determining how many bytes Chromium still needed.

## Cadence and minimum discard size

A second set of 16-launch VMs varied cadence and the minimum size of a free low-memory interval offered for discard. The private-frame pool still offered complete free chunks. Each cell below is a median across three VMs. Warm time is calculated within each VM over launches 2–16 before taking the median.

| Policy | Warm startup | Peak through launch 16 |
|---|---:|---:|
| Regular policy | 337.6 ms | 791.0 MiB |
| Both pools every wait | 370.8 ms | 675.9 MiB |
| Both pools every second wait | 353.8 ms | 699.8 MiB |
| Both pools every fourth wait | 341.2 ms | 711.6 MiB |
| Every wait, low-memory minimum 8 MiB | 354.3 ms | 732.1 MiB |
| Every wait, low-memory minimum 32 MiB | 347.3 ms | 747.8 MiB |
| Apple Container | 203.8 ms | 704.8 MiB |

The low-memory minimum is 256 KiB unless otherwise stated. Raising it avoided some of the time penalty while retaining more host backing. The second-wait margin against Apple was only 5 MiB. This is a workload- and lifetime-specific crossover.

The clean build with --discard-interval 1 reproduced the initially timed guest byte for byte. The minimum-size diagnostics used a separate matched image layout carrying two configuration words for cadence and minimum size. Some short trials overlapped local kernel compilation. [Per-VM results](vms.csv) and [within-launch footprint samples summarized by launch](launches.csv).

## Sustained use

Two independent VMs per case ran 64 sequential Chromium launches. Each launch created a fresh profile, verified the JavaScript result and exited. Times are medians of per-VM warm medians over launches 2–64. Memory is the median of the two VM lifetime peaks observed through launch 64.

| Profile handling | Guest and policy | Warm time | Peak |
|---|---|---:|---:|
| Retain profiles | Kykeon regular | 351.4 ms | 985.9 MiB |
| Retain profiles | Kykeon every wait | 385.9 ms | 935.4 MiB |
| Retain profiles | Apple Container | 203.7 ms | 782.4 MiB |
| Delete each profile | Kykeon every wait | 378.1 ms | 761.2 MiB |
| Delete each profile | Apple Container | 199.0 ms | 686.2 MiB |
| Reap children and delete profile | Kykeon every wait | 378.9 ms | 754.1 MiB |
| Reap children and delete profile | Apple Container | 199.3 ms | 685.2 MiB |

The guest timer includes the wait for Chromium and, in the final pair, reaping adopted children. The host interval also covers removing the profile directory. Median host intervals for that pair were 381.5 ms and 200.0 ms respectively. The Kykeon drivers collected 294 and 293 adopted children, versus 256 in each Apple VM. All 256 collection attempts across the four VMs drained before their deadline. The smaller peak from deleting profiles shows that accumulating browser data contributed to the earlier growth. A long-lived Kykeon VM still exceeded Apple's peak after removing that factor.

## Cost of returning backing

Two additional VMs per configuration ran the 16-launch test with macOS task counters sampled on launch boundaries. Warm median host task faults rose from 3,658 with the regular policy to 27,578 with every-wait discard. Host system CPU rose from 11.4 to 26.8 ms per launch. Apple recorded 970 faults and 14.1 ms. Median disk page-ins were zero for all three. The fault increase is consistent with having to back discarded memory again on the next launch. The counters cover the VM process and do not identify individual guest addresses. [Host counter samples](host-counters.csv)

To reproduce the driver variants, apply checkpoints.patch to benchmarks/repeated-launch.c, then apply clean-profile.patch for the deletion variant and reap-clean.patch for the final variant. Use sample-footprint.py on macOS with the VM process basename, the expected launch count and the host launch command after a double dash. Run one VM at a time.

## Which pool drives the peak?

The experimental build accepts `--low-discard-interval 1` in place of `--discard-interval 1` in the build command above. This sweeps dirty free low-memory ranges on every successful init wait. Add `--discard-idle-frames` to sweep released private-frame chunks every fourth wait.

The first comparison used the same kernel binary with two configuration words to independently enable or skip the pools for the entire 16-launch test. Each enabled pool was swept after every successful init wait. Two VMs ran each policy in opposite orders. A separate repetition collected host counters. Each column is a median of two per-VM values. The startup and fault columns use launches 2–16. Peak covers VM startup through the last launch.

| Pools swept | Warm startup | Peak host footprint | Host task faults per warm launch |
|---|---:|---:|---:|
| Neither | 335.5 ms | 804.2 MiB | 3,626 |
| Private frames | 350.9 ms | 789.0 MiB | 10,472 |
| Low memory | 352.2 ms | 684.0 MiB | 20,756 |
| Both | 364.1 ms | 676.5 MiB | 27,568 |
| Apple Container | 203.2 ms | 705.0 MiB | 963 |

Low-memory discard alone reduced peak footprint by about 120 MiB relative to the disabled control. Adding frame discard saved another 7.5 MiB and increased median startup by about 12 ms. Even the disabled control executed 3.64 billion instructions per warm launch in the VM process, compared with 1.75 billion for Apple. Turning on both pools raised that to 3.90 billion. At the first host sample during launch 16, however, the low-only VMs already occupied 429 MiB versus 310 MiB when sweeping both pools. Frame reclamation had a larger effect between launches than on the active peak. Some trials overlapped local compilation. [Host counters](pool-host-counters.csv)

A second two-VM comparison kept the first or last 1 or 4 MiB of each eligible free low-memory range backed, with both pools swept every wait. The original 256 KiB discard minimum applied to the remaining aligned interior. Keeping a 1 MiB prefix or suffix yielded 361.7 or 363.6 ms and peaked at 702.5 or 700.3 MiB. Keeping 4 MiB yielded 353.7 or 351.4 ms and 738.2 or 727.1 MiB. The matched full-range control measured 369.6 ms and 677.3 MiB. Apple measured 203.9 ms and 704.8 MiB. These range experiments changed both time and footprint in the same direction as reducing discard frequency.

With 64 retained profiles and the buildable low-only policy, the median warm launch took 373.8 ms and peak reached 949.0 MiB. Sweeping both pools every wait measured 388.1 ms and 936.8 MiB. Apple measured 205.9 ms and 783.2 MiB in the same batch. Both Kykeon configurations completed all 64 launches in both VMs. Each low-only VM logged exactly 64 low-memory sweeps.

The low-only image passed the runtime, wait and two ELF checks with both the discard-capable and fallback tenders. A 16-round fork and memory-reuse test checked zero initialization, every byte written by each child, and the parent's live data after every wait. The capable tender discarded a low range at every wait. The fallback completed the same test without a discard.

In a separate matched run, sweeping low memory every wait and frames every fourth wait measured 377.6 ms and 938.6 MiB over 64 launches. The Apple controls measured 203.8 ms and 782.7 MiB. Both mixed-policy VMs logged the expected 64 low-memory and 16 frame sweeps. [Per-VM results](pool-trials.csv) and [individual launches and discard totals](pool-launches.csv).

A [footprint-target comparison](footprint-target/README.md) tests early low-memory sweeps and checks whether retaining recently used backing below a measured VM footprint can reduce refaults on subsequent Chromium launches.
