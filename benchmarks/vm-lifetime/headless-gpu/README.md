# GPU startup flags across fresh Chromium processes

Each launch used a fresh profile and checked the JavaScript result of 42 and a successful Chromium exit. The host measured the full VM command and sampled the VM process's lifetime peak physical footprint. Each cell below gives the median of the individual VMs' median browser time after launch one, followed by the median VM peak. All guests used 4 GiB and one vCPU. No file preload was requested.

| Eight launches per VM | Kykeon ownership guest | Apple Container |
|---|---:|---:|
| Default GPU settings | 331.2 ms / 772.7 MiB | 199.9 ms / 688.0 MiB |
| Disable GPU | 326.0 ms / 773.5 MiB | 200.0 ms / 688.3 MiB |
| Disable GPU, run GPU service in browser | 307.9 ms / 716.0 MiB (one complete VM) | 196.2 ms / 685.3 MiB |

The third mode completed only one of three Kykeon VMs. The other two drivers returned 126, indicating an unsuccessful Chromium exit. Their verified partial launches are included in the data. All six default and disable-GPU Kykeon VMs and all nine Apple VMs completed. Running the GPU service in the browser changes its process isolation.

A follow-up used the experimental tuned guest with best-fit placement, shared backing lifetime, heap-growth collection, indexed waits, timer sweep and idle discard. All three VMs per platform and mode finished 16 launches. The default and in-process modes respectively measured 355.1 and 316.8 ms on Kykeon, with 794.4 and 748.0 MiB peaks. Apple measured 223.8 and 199.9 ms, with 702.8 and 699.6 MiB peaks. Some holdout trials overlapped host kernel compilation. The timing difference cannot be attributed entirely to the flag.

A separate comparison on that same tuned guest tested delaying GPU initialization with --disable-gpu-early-init. All four VMs per platform and mode completed 16 launches. Kykeon moved from 324.4 to 323.8 ms and 791.4 to 794.3 MiB. Apple measured 200.0 ms both ways and 702.7 versus 702.3 MiB.

[VM outcomes](vms.csv) include the number of verified launches per VM. [Launch timings](launches.csv) include partial batches. The [GPU mode change](headless-gpu.patch) and [early initialization change](gpu-init.patch) apply separately to the parent directory's batch driver. In the first two studies mode 0 is default, 1 adds --disable-gpu, and 2 also adds --in-process-gpu. Mode 1 in the early-init study adds only --disable-gpu-early-init.
