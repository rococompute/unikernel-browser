# Fixed syscall sets and integer comparisons during Chromium startup

Three independent one-vCPU, 4 GiB VMs per build ran 16 headless Chromium processes with fresh profiles and verified the offline calculator and exit status. Warm latency and retired instructions are medians across launches 2–16 within each VM, followed by a median across VMs. Memory is the median host VM process lifetime peak sampled through launch 16. These repeated-launch measurements use the experimental ELF-ownership kernel.

| Experiment | Build | Warm launch (ms) | Host instructions (billions) | Peak (MiB) |
|---|---|---:|---:|---:|
| Generated OCaml | Control | 371.0 | 3.666 | 788.9 |
| | Integer pattern matching | 352.4 | 3.611 | 784.0 |
| | Apple Container | 216.1 | 1.775 | 704.3 |
| Verified source | Control | 350.3 | 3.657 | 789.6 |
| | Direct equality tests in Soma | 357.7 | 3.614 | 783.9 |
| | Fast integer comparison in C | 363.1 | 3.623 | 797.0 |
| | Apple Container | 227.9 | 1.772 | 704.7 |

The generated prototype replaced 28 constant-list membership tests in the packet, stream, namespace and kernel modules with integer pattern matches. The source prototype replaced the fixed lists in five Soma policies with short-circuit equality tests. All five policies verified and extracted. The generated pattern matches and the extracted equality tests produced different machine code. Both changes reduced instruction counts in every paired VM. Only the generated version improved warm latency in all three pairs. [Generated comparison](cpu.csv), [source patch](source.patch) and [source comparison](source-cpu.csv).

An independent instrumented kernel counted calls to the OCaml generic comparator up to each successful driver wait. In six warm launches across two VMs, 98% of calls compared two immediate integers. The hash-table lookup paths and Lwt's integer-key storage map account for most of them. For the three immediate comparisons in Hashtbl.find_opt, a second diagnostic used the saved caller from the pinned compiler's stack frame to attribute comparisons one level further. Counts include runtime work between driver waits. The C prototype handles two immediate integers directly and invokes the original comparator on all other inputs. [Comparison sites](probe-sites.csv), [lookup callers](find-sites.csv) and [prototype body](immediate.c).

Two VMs per configuration then ran 64 calculators, alternating the configuration order between batches. With the verified syscall change and integer comparator together, the warm medians were 386.5 and 393.8 ms, versus 388.3 and 375.6 ms on the controls. The lifetime peaks fell from 985.6 and 989.5 MiB to 959.4 and 975.7 MiB. Apple took 243.3 and 240.0 ms and peaked at 783.1 and 782.4 MiB. Host resource counters and wall times varied between batches. Local compilation overlapped some trials. [All 384 launches](endurance.csv).

The standard browser kernel also ran six fresh VMs per build and workload in all six platform orders. The Soma change took 420.6 ms for headless DOM and 596.6 ms for the visible Xvfb frame, versus 474.0 and 610.1 ms for its control and 387.5 and 401.4 ms on preloaded Apple. Peak footprints were 568.3 and 651.1 MiB for the change, 568.5 and 641.4 MiB for control, and 961.6 and 990.5 MiB for Apple. Timing includes browser startup through verified output and excludes VM creation and Apple file preload. All 36 launches passed. The source change remains experimental. [Fresh-VM measurements](fresh.csv).

## Integer keys in Lwt sequence-local storage

Lwt's persistent storage map declares integer keys and supplies the polymorphic comparator. Changing that comparator to Int.compare removed a generic call at the map's comparison site. In the three 16-launch VMs, the candidate's per-VM medians were 372.7, 354.1 and 368.2 ms, versus 439.9, 367.9 and 369.4 ms on control. All three pairs retired fewer instructions and used less peak memory. The first control was unusually slow. At 64 launches the time difference reversed in both pairs. The candidate took 416.1 and 399.2 ms, versus 403.1 and 376.6 ms. The change in peak memory also reversed between pairs. [One-line patch](int-key.patch), [short runs](int-key.csv) and [sustained runs](int-key-sustained.csv).

On the standard browser kernel six fresh VMs per case favored the new comparator for both headless and headful latency. Twelve more alternating pairs per workload put the median paired latency difference at −1.0 ms headless and +0.5 ms headful, with peak changes of −0.2 and −0.6 MiB. The candidate passed the runtime, wait, static executable and PIE executable checks. These measurements do not establish a repeatable startup gain from the one-line change. [Fresh comparison](int-key-fresh.csv) and [alternating pairs](int-key-pairs.csv).

In two instrumented four-launch VMs the most frequently queried key had ID 1. The diagnostic reported each time a (key, cardinality) count reached a multiple of 16,384. Each VM reported at least 163,840 such lookups with one binding, 376,832 with two and 65,536 with three. A separate candidate used a copy-on-update array for the first eight key IDs and an integer map for the rest. A differential test comparing retained snapshots with Map.Make(Int) passed 40,000 updates and 23,040,000 lookups. Three 16-launch VMs measured 356.4 ms versus 357.7 ms on control and 223.9 ms on Apple. The candidate peaked at 799.9 MiB versus 794.3 and 704.7 MiB. [Threshold counts](storage-lookups.csv), [storage experiment](dense-keys.patch) and [browser measurements](dense-keys.csv).

Two further four-launch VMs attributed the outer caller for integer comparisons reached through find_opt and mem_in_bucket. Where the immediate caller was run_invoke, the diagnostic also read its saved return address at the checked instruction offset. Most resulting samples still belonged to effect-loop workers. Across the six warm launches, 171,444 comparisons reached a browser frame helper and 122,477 reached the fork-range helper. These are comparison counts and leave the cost of the surrounding operations unattributed. [Outer caller counts](outer-sites.csv).

A separate experiment measured how often the generic hash received simple values and compared an equivalent integer and string shortcut across fresh and repeated launches. [Hash input counts and browser measurements](leaf-hash/README.md)
