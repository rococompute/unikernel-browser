# Reclaiming unused private-frame chunks

The existing idle-discard pass scans free low-memory intervals. The private-frame allocator separately reserves part of guest RAM for fork snapshots and private pages. Releasing a 2 MiB chunk makes it available to the guest, while its physical backing can remain charged to the host VM. The optional frame sweep records released chunks, groups adjacent unused chunks, and asks the tender to discard their backing. The allocator clears a chunk's eligibility when it claims it again. If a request fails, the range remains eligible for a later sweep. The sweep runs synchronously on the single guest vCPU.

Build the discard-capable tender and experimental guest from the browser checkout:

```sh
scripts/build-tender --idle-discard
python3 benchmarks/elf-ownership/build-experiment.py --best-fit --shared-lookup \
  --shared-lifetime --collect-on-heap-growth --discard-idle-frames --indexed-wait --timer-sweep
```

The new option enables the existing idle-discard capability and sweeps the private pool every fourth successful init wait. A tender lacking the capability runs the same image without either discard operation. [Guest change](idle-frames.patch).

## Measured effect

Two fresh VMs per configuration each ran 32 new Chromium processes with fresh profiles, one vCPU and 4 GiB. Each launch verified the calculator DOM and successful exit. The control had the same tuned ownership kernel configuration and low-memory discard, with the private-frame sweep disabled in its diagnostic image. The host read process footprint about 60 ms into the driver's 250 ms idle checkpoints. Warm time is the median of the two per-VM medians over launches 2–32. The idle and peak columns are medians across the two VMs at the final checkpoint.

| Configuration | Warm browser startup | Idle at exit 32 | Peak through exit 32 |
|---|---:|---:|---:|
| Kykeon control | 341.8 ms | 540.0 MiB | 860.1 MiB |
| Kykeon with private-frame discard | 346.5 ms | 424.7 MiB | 862.9 MiB |
| Apple Container | 204.0 ms | 731.2 MiB | 731.2 MiB |

The new option reduced final idle footprint by 113.7 and 116.9 MiB in the two paired runs. The active browser still needs the frames again. Measured peak usage and startup time remained above Apple. [Per-launch timings and returned chunks](public-launches.csv) and [host footprint at each checkpoint](public-checkpoints.csv).

An earlier diagnostic compared reclaiming every wait or every fourth wait in 16-launch VMs. At the final idle checkpoint, the four-wait mode used 324.5 and 320.6 MiB versus 429.6 and 429.8 MiB on the control. In a separate four-VM batch without artificial pauses, median full-command times for control, every wait and every fourth wait were 5,570, 5,762 and 5,577 ms. Corresponding peaks were 791, 790 and 794 MiB. Every-fourth-wait guests submitted 228–231 chunks across four passes each. These counts include reuse of the same guest range.

A second diagnostic scanned after dropping a snapshot root. Returning every released chunk took 5,899 ms for the full command and peaked at 785 MiB. Keeping eight free chunks in reserve took 5,703 ms and peaked at 787 MiB. Its matched control took 5,665 ms and peaked at 804 MiB. Each result is the median of three VMs. Some diagnostic trials overlapped local compilation. [Full command measurements](vms.csv), [browser launches](launches.csv), [idle checkpoints](checkpoints.csv), [wait diagnostic](wait-diagnostic.patch) and [retirement diagnostic](retirement-diagnostic.patch). In the retirement series frame_passes counts attempted sweeps, including those that returned zero chunks.

## Validation

The buildable option passed the repository's runtime, wait, fixed ELF and PIE ELF checks both on the discard-capable tender and on the ordinary tender. A separate guest exercised 16 rounds of anonymous allocation, checked initial zeroes and data after writing, and verified a persistent parent allocation after every wait. The capable tender returned nine chunks at each of waits 4, 8, 12 and 16. The ordinary tender completed the same check with zero frame-discard requests. [Memory workload](churn.c).
