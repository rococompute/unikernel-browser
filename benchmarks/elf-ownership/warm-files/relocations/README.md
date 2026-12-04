# Packed relative relocations with Chromium's target addresses

All 1,576 archive pages intersecting Chromium's .rela.dyn section appeared in both startup traces. The table occupies 25,807,368 bytes and contains 1,075,222 AArch64 RELATIVE relocations and 85 other entries. The relative relocations write to 2,992 distinct 4 KiB pages. All destinations are distinct and eight-byte aligned.

Two static assembly sources generated dynamically linked PIEs with exactly that many relative pointers. One placed the pointers consecutively. The other preserved every relative target's offset from the first target and the first target's offset within its 4 KiB page. Both use a common pointed-to symbol. The first instructions at entry report the guest monotonic clock through a pipe. The executable then calls glibc and scans the whole pointer array, checking values and the expected count in the spaced variant. The parent measures exec through entry and through successful exit.

For each layout the same assembly object was linked twice using ld.lld, once normally and once with `-z pack-relative-relocs`. Both used `-pie -m aarch64elf -e _start --dynamic-linker /lib/ld-linux-aarch64.so.1 -z relro` and the fixture's arm64 libc.so.6. The driver ran eight alternating pairs per VM, reversing the order on the next round. Four VMs per platform and layout completed 256 verified process launches in total. The first pair per VM is present in the CSV and excluded from the medians below. The binaries were copied into each Apple VM before timing.

| Layout | Platform | Ordinary RELA, exec to entry | Packed RELR, exec to entry |
|---|---|---:|---:|
| Contiguous | Apple Container | 2.181 ms | 1.592 ms |
| Contiguous | Kykeon | 1.590 ms | 0.842 ms |
| Chromium target offsets | Apple Container | 2.766 ms | 2.689 ms |
| Chromium target offsets | Kykeon | 1.662 ms | 1.689 ms |

Packing reduced the spaced fixture from 38,393,944 to 12,781,640 bytes. The space saving persisted with realistic target spacing, while the contiguous fixture's timing improvement did not. Both runtime loaders support the packed format. This experiment measures isolated dynamic executables and supplies no end-to-end measurement of a relinked Chromium.

The [assembly](contiguous.S), [spacing generator](make-spaced.py), [timing driver](driver.c) and [measurements](runs.csv) are included. The generator accepts the browser root archive and an assembly output path. Assemble each source with `zig cc -target aarch64-linux-gnu -c`, then use the linker options above.
