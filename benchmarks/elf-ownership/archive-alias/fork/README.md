# Avoiding archive comparisons during fork

Kykeon checks a private page against its recorded archive origin before publishing an immutable mapping to the child. A previous archive read alone cannot establish equality because the process may have modified the bytes. With the experimental HVF tender, some private guest addresses still map the exact read-only archive pages. Their first write or a checked host buffer access removes the alias.

Two experiments exposed this information to the fork code. Both retained its origin, page permission and identity checks and fell back to the full byte comparison without an exact match. The range-query version made 67,281 hypercalls and requested nearly 12 million page checks in one headless launch. It avoided 59,344 comparisons but increased median startup from 353.8 to 396.0 ms across eight fresh VMs per mode.

The second version registered a 2 MiB table in guest-kernel memory before the first alias. Each entry contains the original file offset plus one, or zero when there is no alias. The tender updates the entry on registration, write promotion, checked host access and discard. It accepts the table outside the EL0 user-memory grant and runs with synchronous network I/O and a single vCPU. The guest reads the table directly during fork. The experimental [guest patch](match-guest.patch) and [tender patch](match-tender.patch) layer on the parent directory's archive-alias patches. This protocol uses experimental hypercall 13 and feature bit 29.

| Workload | Ordinary comparisons | Table-assisted comparisons |
|---|---:|---:|
| Fresh JavaScript median, eight VMs | 360.2 ms | 348.1 ms |
| Fresh Xvfb frame median, eight VMs | 437.0 ms | 351.9 ms |
| JavaScript launches 2–16, mean per VM | 368.5 / 368.2 ms | 358.1 / 357.8 ms |
| Lifetime peak for 16 launches | 915 / 935 MiB | 944 / 938 MiB |

In a separate 16-launch VM, the guest performed the original full byte comparison on all 949,484 pages for which the table reported a match. Every comparison agreed and all 16 calculator launches verified the output and exit code. Consecutive forks can revisit a page. The counter measures skipped comparison work, not distinct resident pages. [Fresh trials](fresh.csv), [persistent trials](persistent.csv) and [VM counters](counters.csv).

A separate experiment on the ordinary archive kept up to 4,096 immutable copies of unaligned archive pages in the executable frame pool. Two VMs used 421 and 405 slots and served more than 13,000 repeat lookups each. The candidate averaged 346.1 and 346.2 ms over launches 2–16 against 348.7 and 346.0 ms for ordinary copying. Its lifetime peaks were 1,030 and 1,027 MiB against 1,025 and 1,018 MiB. The initial diagnostic used kernel heap pages and stopped on an instruction fetch because that memory is non-executable. The measured candidate used the existing executable frame grant and synchronized instructions before publishing a page.

In the CSVs, `old` and `off` denote ordinary byte comparisons, and `alias` and `lazy` denote the query or table optimization in that batch. In the table audit the first counter counts mismatches. In the query batch the four counters count calls, pages requested, comparisons skipped and comparisons performed. The unaligned cache counters count eligible lookups, hits, inserted pages, refused insertions, ordinary materializations and snapshot interning lookups.

## Holdout against the shipping guest and Apple Container

Twelve fresh VMs per platform and workload ran all platform orders twice. Each used one vCPU and a 4 GiB ceiling. The candidate used the aligned test archive. The shipping guest used its regular archive. Apple Container preloaded its guest files before timing. Startup excludes VM boot and explicit preload. Peak footprint includes the VM's startup and preload.

| Mode | JavaScript ms | Peak MiB | Xvfb frame ms | Peak MiB |
|---|---:|---:|---:|---:|
| Shipping Kykeon | 358.3 | 568.6 | 376.7 | 623.5 |
| Archive alias with table | 341.0 | 435.2 | 468.4 | 486.2 |
| Apple Container, preloaded | 318.1 | 961.5 | 320.5 | 990.2 |

Headless improved against shipping Kykeon, while the headful improvement seen in the preceding same-image comparison did not repeat in this holdout. All 72 launches passed. [Per-VM results](holdout.csv)

Extending the same check to the individual-page fallback found four additional matches across 16 launches in the first candidate VM, with 541,517 unsuccessful checks. In that VM the range-based path already skipped 949,500 comparisons. Across two VMs per mode the extended version averaged 354.9 and 362.8 ms for launches 2–16 versus 358.6 and 361.8 ms for range-based checking alone. [Individual-page extension trials](single-page.csv)
