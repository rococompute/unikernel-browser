# Batching modified archive pages during Chromium fork

The release scans runs of identity-mapped guest pages that match the read-only archive. At the first mismatch it returns to the individual page handler. The mixed variant keeps processing changed bytes in the same loop, acquiring an immutable private frame or reusing the zero frame with the existing permissions. This avoids restarting the page-table and archive lookups for each subsequent changed page.

In two headless runs each, the mixed path handled 60,577 equal pages and 21,801 changed pages. Of the changed pages, 21,679 followed another change in the same run. The corresponding headful counts were 56,532 equal pages and 18,836 changed pages, with 18,714 following a change. Counts include revisits across different forks. [Counters](counts.csv)

On an M4 Pro with one vCPU and 4 GiB, the executable-layout control changed one data word in the same guest image to enable or disable processing dirty pages in the loop. Twelve launches per variant and workload alternated order. The last four launches also measured VM-process lifetime peak physical footprint.

| Mode | Headless DOM to exit, ms | Headless peak, MiB | Xvfb to verified frame, ms | Headful peak, MiB |
|---|---:|---:|---:|---:|
| Stop at mismatch | 374.1 | 568.5 | 372.0 | 622.1 |
| Continue through mismatch | 376.0 | 568.2 | 379.4 | 645.6 |

A separate candidate checked the parent page-table permissions before requesting an archive view. Across ten launches per case it saved 2.2 ms headless and added 6.4 ms headful relative to the release. All 136 timed launches and four counter runs passed. The release retains its existing fork implementation. [Raw timings](startup.csv)

The mixed and guard patches each apply to runtime/shared_frames.c in the release. The switch patch applies on top of the mixed patch. The matched control replaces the middle 32-bit word in the unique little-endian sequence 0x4ba17e62, 1, 0x231ff7c9 with zero after linking.
