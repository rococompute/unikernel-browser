# Private-page mapping during Chromium startup

On the standard browser kernel, two diagnostic VMs classified every lx_space_map request through the last address-space destruction during the headful calculator. Each counted 42 missing leaf tables, 1,105 zero entries and 277 entries with different values. Neither observed an identical entry. The 1,105 zero entries already use the release fast path. These counts cover requests whether or not the root held cached translations. [Diagnostic counts](mapping-counts.csv)

Six fresh VMs per configuration ran in all six orders on the same host. Each VM had one vCPU and 4 GiB. The timer ran from display startup to the verified calculator pixels. Peak host memory covers the VM process through teardown. Apple read the Chromium, library and X11 files before timing. Kykeon used an isolated Ethernet socket and the same read-only root archive for both builds. The control's loadable ELF segments matched the standard browser image.

| Experiment | Build | Median frame time | Median peak footprint |
|---|---|---:|---:|
| Identical private entry | Release control | 348.9 ms | 624.3 MiB |
| | Return on exact entry match | 463.8 ms | 644.9 MiB |
| | Preloaded Apple Container | 337.8 ms | 989.8 MiB |
| Single-page invalidation | Release control | 382.8 ms | 631.0 MiB |
| | Invalidate changed private leaf by address | 354.5 ms | 628.0 MiB |
| | Preloaded Apple Container | 335.4 ms | 991.3 MiB |

The second experiment cleared a valid non-global leaf in the cached, inactive user root and invalidated the address for its ASID before publishing the replacement. Six trials suggested a speed gain. A second batch alternating candidate and control across 16 pairs reversed it. Median paired differences were +11.0 ms and +2.6 MiB. The candidate won 7 of 16 pairs on speed and 4 on footprint. All 68 timed frames passed across the three batches. The two changes remain experiments. [Identical-entry patch](identical.patch), [initial frames](identical-frames.csv), [single-page patch](single-page.patch), [three-way comparison](single-frames.csv) and [paired repeat](single-repeat.csv).
