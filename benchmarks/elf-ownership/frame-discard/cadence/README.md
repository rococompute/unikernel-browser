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
