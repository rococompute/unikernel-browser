# Calculator startup including the VM lifecycle

One timed host command created a fresh VM, ran a batch of Chromium processes sequentially, then destroyed the VM. Each process used a new profile, rendered the same local JavaScript calculator, returned 42 and exited successfully. Both platforms had a cached arm64 image, one vCPU, 4 GiB, the same static driver and Chromium flags, and no preload step. Image preparation was outside the timer. Each cell is the median of four independently started VMs. Peak memory is the host VM process lifetime physical footprint, sampled through proc_pid_rusage. Command time includes setup, all browser work, guest shutdown and CLI exit. Other host processes, including Apple's container service, are outside the footprint measurement.

| New Chromium processes per VM | Kykeon command | Apple command | Kykeon peak | Apple peak |
|---:|---:|---:|---:|---:|
| 1 | 559 ms | 1,420 ms | 571 MiB | 672 MiB |
| 4 | 1,549 ms | 2,061 ms | 676 MiB | 681 MiB |
| 8 | 2,888 ms | 2,901 ms | 773 MiB | 688 MiB |
| 16 | 5,660 ms | 4,559 ms | 1,027 MiB | 703 MiB |

This table uses the experimental ELF-ownership guest, which can launch Chromium repeatedly. On the shipping guest, the eight-process attempt returned 126 after the second Chromium process lost its zygote. A separate single-process comparison on the shipping guest completed all four trials at 555 ms and 571 MiB, versus 1,441 ms and 672 MiB on Apple. At four launches the median difference in peak footprint was only 5 MiB. [VM totals](vms.csv), [individual browser timings](launches.csv), [shipping guest totals](shipping-vms.csv) and [shipping guest browser timings](shipping-launches.csv).

At 16 launches, a third arm used the existing experimental guest with best-fit placement, shared backing lifetime tracking, heap-growth collection, indexed wait and timer sweep. It ran on the same discard-capable tender with reclamation enabled or disabled. Enabled runs took 5,393 ms and peaked at 790 MiB. Disabled runs took 5,436 ms and peaked at 800 MiB. All four enabled VMs ran exactly one discard pass, at the last wait, with a median cost of 2.54 ms included in command time. That pass cannot release memory before an earlier peak. The persistent gap to Apple remains.

The driver is the [repeated-launch program](../repeated-launch.c) with this [argument wrapper](driver.patch), compiled as a static arm64 musl executable. Both images included it as /batch-driver. The Apple image added it as one OCI layer to the local benchmark image. Kykeon used the repeated-launch root tar with the binary appended and the read-only block view enabled. The host used a blocking wait for command completion and sampled VM footprint on a separate thread.
