# Empty Unix socket reads during Chromium startup

Eight Kykeon traces tracked which socket handler executed each recvmsg between the calculator page’s response end and entry into its script. All 12,190 calls returning EAGAIN used named Unix streams. The packet handler delivered 6,006 payloads. Named streams delivered 277 more. The empty reads accounted for 40.35 ms of synchronous handler time summed across all eight intervals. Chromium’s main browser thread made 8,219 of them. Named-stream rows have a vector count of zero when the tracer only recorded the route. [Per-launch route counts](routes.csv) and [thread observations](threads.csv)

## Cost per empty read

A static arm64 probe repeatedly called recvmsg on an open, empty Unix socket. Every call had to return EAGAIN. For the named-stream case the receiver accepted a nonblocking connection. Each combination ran in six fresh VMs, using all six platform orders. Each observation covers 16,384 calls. The probe measured one vector first on every VM, so comparisons below use the same vector count and ordering on each build. [Named-stream probe](named-probe.c) and [socketpair probe](packet-probe.c)

| Prototype and socket | Vectors | Release (µs/call) | Prototype (µs/call) | Apple (µs/call) |
|---|---:|---:|---:|---:|
| Decode one vector in the packet handler, socketpair | 1 | 1.067 | 1.098 | 0.160 |
| Decode one vector in the network policy, named stream | 1 | 2.468 | 2.371 | 0.160 |
| Handle an empty nonblocking named stream directly | 1 | 2.284 | 1.122 | 0.176 |
| Same empty-stream experiment, ordinary two-vector path | 2 | 2.197 | 2.299 | 0.182 |

The network-policy change reads the one vector's length and address in the original order and skips construction of the general iterator. The direct empty-stream variant also checks the open writer, receive queue, descriptor flags and message shape. For its supported case it reads the header and vector, clears the control length and message flags, and returns EAGAIN. Other cases use the ordinary implementation. All three variants passed Soma verification, extraction and the guest runtime suite. [Packet patch](recv-one-source.patch), [network-policy patch for Kykeon](named-recv-source.patch), [named-stream patch](named-empty-source.patch) and [binding declarations](named-empty-bindings.patch)

A separate comparison on the release and direct empty-stream kernels checked returned bytes, errno, flags, control length and name length on seven inputs including queued data, EOF, zero and two vectors, a zero-length vector and a source address buffer. The two kernels produced identical output on these cases. In eight further traced browser launches the new path served all 12,960 EAGAIN results in the measured intervals. It used 26.09 ms summed across those calls. The samples are independent and have different call counts. [State probe](receive-state.c), [observations](receive-state.csv) and [in-browser path counts](hits.csv)

## Browser launch results

A six-pair check used the ordinary calculator, browser arguments and X11 pixel verifier with Chromium tracing disabled. The guest recorded recvmsg outcomes and printed them after verification. From startup through the verified frame, the median number of empty named-stream receives was 2,281 on the control and 2,046.5 on the direct path. Median cumulative handler time fell from 8.41 to 4.09 ms. These observations include guest instrumentation overhead. [Ordinary first-frame counts](ordinary.csv)

The independent repeat used all 24 orderings of the two candidate kernels, release and preloaded Apple. The first 16 rounds measured launch time. Eight additional rounds sampled peak VM-process footprint. Each case occupied each order position equally often within each measurement group. Each fresh VM had one vCPU and 4 GiB, and ran either the headless DOM check or the visible calculator pixel check. [All 192 repeat observations](repeat.csv)

| Fresh VM, median | DOM (ms) | Frame (ms) | DOM peak (MiB) | Frame peak (MiB) |
|---|---:|---:|---:|---:|
| Release | 380.2 | 414.9 | 568.5 | 627.5 |
| Network-policy one-vector path | 379.6 | 409.6 | 567.1 | 627.6 |
| Direct empty named-stream path | 379.6 | 396.6 | 568.1 | 635.6 |
| Preloaded Apple | 325.3 | 342.1 | 961.7 | 990.5 |

The direct path finished the frame sooner in six of the 16 matched rounds. Its median within-round difference was 15.3 ms slower, despite the lower median across all launches. The first six-round batch also had a slower frame median on the direct path, 496.8 versus 404.9 ms. Both the paired results and footprint matter when interpreting the isolated socket improvement. [Direct path initial trials](named-empty-results.csv), [one-vector initial trials](named-recv-results.csv) and [packet-handler initial trials](recv-one-results.csv)

Combining the direct named-stream path with the [longer first turn after an I/O wakeup](../io-wakeup.patch) gave a fresh verified-frame median of 551.2 ms and 655.0 MiB, versus 411.8 ms and 636.0 MiB on release. A separate repeated-launch test built the ELF ownership control and combined candidate with the same allocator, timer and idle-discard settings, including discard on every wait. Three 16-launch VMs per configuration started a fresh-profile headless browser and verified the DOM on every launch. Taking each VM's mean over launches 2–16, then the median across VMs, gave 407.3 ms and 3.90 billion retired instructions on the control, 413.1 ms and 3.86 billion on the combination, and 234.8 ms and 1.79 billion on Apple. Median final VM peaks were 678.8, 675.3 and 704.3 MiB, respectively. The ownership guest and discard settings matter when comparing these peaks with longer runs. [Combined fresh comparison](combined-fresh.csv) and [all 144 repeated launches](combined-persistent.csv)

## Startup measured from the host command

Twelve additional fresh VMs per platform and workload ran the shipping configuration. Each of the six case orderings ran twice. Host latency begins just before starting the launcher and ends when the verified pixel marker or successful DOM completion arrives on its console. Guest time begins inside the VM. In the preloaded Apple case, the guest browser timer starts after reading the browser and library files into the guest cache. The host timer includes that read. Every VM used one vCPU and 4 GiB. The host file cache was allowed to warm naturally.

The host sampled the Solo5 tender or Apple virtualization process through completion. CPU time, retired instructions and peak physical footprint come from the last successful sample before the marker and include work during VM startup and any deliberate preloading. They cover the VM process only. Each row below gives independent medians.

| Workload and platform | Guest browser (ms) | Host launch to result (ms) | VM CPU (ms) | VM instructions (billions) | VM peak (MiB) | Resource samples |
|---|---:|---:|---:|---:|---:|---:|
| Verified frame, Kykeon | 428.5 | 497.2 | 448.1 | 4.21 | 620.5 | 11/12 |
| Verified frame, fresh Apple | 783.9 | 1491.1 | 835.7 | 6.80 | 677.7 | 12/12 |
| Verified frame, preloaded Apple | 388.1 | 1588.2 | 830.1 | 7.35 | 989.9 | 12/12 |
| Headless DOM, Kykeon | 431.1 | 495.0 | 452.1 | 4.15 | 568.5 | 12/12 |
| Headless DOM, fresh Apple | 792.5 | 1573.4 | 785.6 | 6.11 | 671.6 | 12/12 |
| Headless DOM, preloaded Apple | 391.1 | 1557.3 | 799.5 | 6.80 | 961.4 | 12/12 |

The release reached the result sooner and used less VM CPU and peak memory than fresh Apple on both workloads. Preloading made the Apple browser phase faster on both. In one Kykeon frame run the monitor missed the VM process, leaving only elapsed times for that trial. An earlier frame launch stopped the harness when its last resource sample exceeded a provisional 50 ms cutoff. The repeat retained all subsequent verified timings and recorded sample age. [Frame observations](host-frame.csv), [DOM observations](host-dom.csv) and [launcher arguments relative to the repository root](launch-commands.json)
