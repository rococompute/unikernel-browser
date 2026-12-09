# Reusing the file-operation callbacks

The mapping probe measured synchronous time inside the file-read callback. Kykeon's VFS obtains a record of operation callbacks on each read. The variant constructs this record once when publishing the operations. The callbacks still read the current clock, disk and file contents when invoked. The functional change is in the canonical Soma source. Both the variant and its unchanged, re-extracted control passed the guest runtime suite. [Soma change](content-operations.patch)

Each isolated probe performed 4,096 reads or private map/read/unmap cycles of the first 4 KiB of a file. It checked eight bytes on every iteration. The source was the executable, a newly written temporary file or the same file after truncation and replacement with different contents. Each build and Apple ran six VMs in all platform orders. The executable was in the guest archive on Kykeon and copied into the container on Apple. The matched control and candidate used the same Soma extractor. [Probe](probe.c), [comparison with release](release-micro.csv) and [matched microbenchmarks](matched-micro.csv)

| Source | Operation | Matched control (µs) | Reused callbacks (µs) | Faster in matched VMs |
|---|---|---:|---:|---:|
| binary | pread | 1.735 | 1.704 | 6/6 |
| binary | mmap | 4.724 | 4.719 | 3/6 |
| written | pread | 1.189 | 1.171 | 6/6 |
| written | mmap | 4.554 | 4.545 | 4/6 |
| rewritten | pread | 1.167 | 1.151 | 6/6 |
| rewritten | mmap | 4.488 | 4.527 | 2/6 |

The record-identity probe wrapped the published VFS callback in two VMs per build. On the unchanged control, both VMs had a median of 6,721 calls per warm launch and returned a distinct record every time. Including the record header, those instances totaled 147,862 words, or 1.13 MiB. On the variant the two VMs had medians of 6,706 and 6,721 calls, with zero identity changes during warm launches. This counts allocations of the returned record only. It does not measure the process's peak or count every temporary allocated during a read. [Instance counts](record-counts.csv)

In an untraced, order-balanced comparison, the matched control and variant took 412.6 and 414.8 ms for the headless DOM, with respective peaks of 569.0 and 568.1 MiB. The visible frame took 412.9 and 428.8 ms, with peaks of 658.5 and 636.9 MiB. Each time is a median of 16 timing rounds and each peak a median of eight separate footprint rounds. The median paired differences for the variant were 2.8 ms faster headless and 10.9 ms slower to the visible frame. [Matched browser measurements](matched-fresh.csv) and [initial six-round comparison](release-fresh.csv)

In the matched 16-launch series, the control took 385.9 ms with 3.873 billion VM instructions and a final peak of 670.7 MiB, the variant took 390.5 ms with 3.871 billion VM instructions and a final peak of 676.4 MiB, Apple took 224.0 ms with 1.770 billion VM instructions and a final peak of 704.4 MiB. Each figure is a median across three VMs. Time and instructions use the mean of launches 2–16 within each VM. The lower allocation count and faster isolated reads did not establish a browser-wide startup improvement. [Repeated headless measurements](matched-repeated.csv)
