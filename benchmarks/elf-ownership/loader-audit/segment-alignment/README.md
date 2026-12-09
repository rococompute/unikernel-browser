# Shared-library alignment during Chromium startup

The arm64 libraries in the browser archive request 64 KiB alignment for their ELF load segments. On the 4 KiB guest, tracing one successful `chrome --version` with the shipping Kykeon kernel counted 85 inaccessible mmap requests and 164 munmap requests. Reducing the advertised segment alignment to 4 KiB eliminated 79 inaccessible reservations and 158 unmaps. The 79 read/execute mappings and 114 read/write mappings remained. [Syscall counts](version-trace.csv)

The experiment changed the alignment fields in place. Archive offsets, library code, segment addresses and file offsets stayed the same. The script selects arm64 shared objects under the distribution library directory and skips files with allocated sections or TLS requiring alignment above 4 KiB. It changed 86 files in the headless archive and 94 in the display archive. The generated headless tar matched the timed experimental tar byte for byte. These checks and browser workloads cover the experiment. A distribution build intended for other applications or page sizes needs its own validation. [Archive preparation script](prepare.py)

## Repeated browser launches

One vCPU and 4 GiB were configured per VM. Each launch used a fresh browser profile, checked the calculator DOM and exited. Kykeon used the experimental ownership kernel for repeated launches. For each VM the timing and retired instructions are means across launches 2 through the end. Footprint is the host VM process lifetime peak at the final launch. Table entries summarize VMs by their median. Three VMs per platform ran 16 launches and two per platform ran 64 launches.

| Launches per VM | Platform and archive | Warm launch ms | Billion instructions per launch | Peak MiB |
|---:|---|---:|---:|---:|
| 16 | Kykeon original | 369.9 | 3.655 | 785.5 |
| 16 | Kykeon 4 KiB | 354.2 | 3.442 | 747.6 |
| 16 | Apple original | 237.1 | 1.763 | 704.9 |
| 64 | Kykeon original | 392.0 | 3.866 | 996.5 |
| 64 | Kykeon 4 KiB | 369.1 | 3.624 | 935.7 |
| 64 | Apple original | 235.0 | 1.772 | 783.2 |

Both 64-launch Kykeon pairs improved in all three metrics. One of the three 16-launch pairs ran slower despite a reduction in instructions and memory. [16-launch samples](persistent-16.csv) and [64-launch samples](persistent-64.csv)

A separate Apple control extracted either the original or the experimental libraries into the writable container filesystem before running the driver. All 94 original hashes matched. Across two VMs per case, original and modified files gave 236.0 and 235.8 ms, 1.787 and 1.794 billion instructions, and 764.5 and 763.3 MiB. Extraction changed the starting footprint, so these figures belong in their own comparison. [Apple archive control](apple-16.csv)

## Fresh startup

Each batch ran six permutations of platform order, measured the VM process footprint, and verified either the calculator DOM or its pixels. The all-library change took 399.6 ms and 550.4 MiB headless against 412.1 ms and 568.3 MiB on the shipping archive. The first verified frame took 578.2 ms and 636.5 MiB against 413.0 ms and 633.6 MiB. Preloaded Apple took 346.4 ms and 961.5 MiB headless and 338.4 ms and 991.0 MiB through the frame.

Changes restricted to files up to 1 MiB increased median time on both workloads. Restricting changes to larger files reduced the frame median from 472.0 to 390.9 ms in that batch and raised headless time from 405.6 to 409.0 ms. A separate layout-only control reordered 79 library slots to match observed object-open order. Only eight slots moved. Content hashes and member metadata matched. DOM time fell by 3.2 ms and frame time rose by 13.3 ms. [Fresh results](fresh.csv) and [per-process loader intervals](loader.csv)

For the Chromium-only display control, both archives added the same private library directory. Only the Chromium invocation set LD_LIBRARY_PATH. A guest check read the effective startup script and resolved Chromium's libraries from that directory. Xvfb and the pixel observer continued using their original files. Across ten alternating pairs, the verified frame took 426.4 ms with the original library copies and 464.8 ms with the modified copies. The effect persists when the display helpers retain their original libraries. [Chromium-only results](chrome-only.csv)

Follow-up guests changed placement and mapping-list removal while a separate page probe timed navigation through verified pixels. [Placement, mapping removal and frame phases](../../mapping-removal/README.md)
