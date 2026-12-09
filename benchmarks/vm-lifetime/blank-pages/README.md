# Concurrent Chromium blank pages on Apple Silicon

Each browser gets a separate dense Kykeon VM, a fresh profile, a guest IP, and its own DevTools port. The launcher keeps Chromium's usual sandbox flags. Every guest mounts the same read-only root filesystem. This benchmark invokes the browser launcher directly. Agora market admission, agent VMs, and the C12 desktop have separate resource costs.

On a 24 GiB Mac, all 24 guests stayed accessible for three minutes with both versions of the Kykeon preview helper. Starting at Kykeon commit `0cddca9`, the helper subscribes to the visible page's DevTools screencast and acknowledges frames as they arrive. Chromium emitted one JPEG in a five-second blank-page check, then delivered a red frame after a background change. Switching to the calculator tab produced a different JPEG and the page evaluated 42. Closing it restored the red tab's frame.

| Combined VM and launcher footprint | After launch | After 30 s | After 180 s |
| --- | ---: | ---: | ---: |
| Periodic screenshots | 10.74 GiB | 13.00 GiB | 14.59 GiB |
| Change-driven frames | 10.04 GiB | 10.16 GiB | 10.46 GiB |

With change-driven capture every browser produced an updated JPEG when its page changed after the hold. System swap usage stayed at the pre-test reading of 6,566 MiB in each run. These are blank-page, three-minute measurements. The new helper's footprint still rose during the hold. [Screenshot run](preview.jsonl) and [change-driven run](change-driven.jsonl).

The rebuilt deployment package passed the same hold with **32 guests**. Combined footprint was 13.43 GiB after launch, 13.98 GiB after 180 seconds and 14.09 GiB after changing the background in every browser and receiving 32 updated previews. Host swap stayed at 6,566 MiB. This used the full 32-slot vmnet test pool. [Packaged 32-browser run](packaged-32.jsonl)

## Reproduce

Use the mounted package and local kernel described in the project README. Set `AGORA_COMPUTE_HVT` to the local browser tender if another Solo5 installation takes precedence. With a package containing the preview helper, run from the project root:

```sh
KYKEON_BROWSER_WATCH=1 python3 benchmarks/vm-lifetime/blank-pages/measure.py 32 --settle 180
```

The harness uses a temporary vmnet pool with one identity per requested guest. After each launch and during the hold it evaluates `document.URL` over every page WebSocket. With capture enabled it checks every initial blank JPEG, changes each page after the hold, and requires a different valid JPEG from every guest. It removes the guests and temporary logs on exit. Omit the watch variable to measure CDP alone.

The JSON lines record the sum of macOS physical footprints by executable in the launched process groups. The harness also samples wired, anonymous, file-backed and compressor memory using vm_stat. The recorded runs include system-wide swap in use, disk space and the free percentage reported by `memory_pressure -Q`. The footprint includes memory charged to the VM processes, which can include compressed memory. It does not capture every system-wide cost, such as filesystem cache, or measure all peaks between samples. Host disk space can change because of other work.

## Renderer startup

In four alternating batches of four blank CDP guests without capture, disabling Chromium's speculative spare renderer saved 50 MiB across the group, about 12.5 MiB per browser. The measurements used a four-second hold. A separate CDP test opened a new page on demand and evaluated the calculator's result. The launcher uses this setting for CDP sessions. [Paired measurements](renderer.csv)

## Disk and guest memory

The screenshot-helper volume was 183,233,177 bytes. Packaging the change-driven helper produced a 183,235,946-byte volume. A 36,635,728-byte kernel copy on local APFS brought the two deployment files to 209.7 MiB. The packaged 395,739,136-byte root archive, including the watcher, resides inside the mounted volume. None of these files needs a copy per browser. Keeping the build tree, downloadable inputs and build caches consumes additional disk space. Each VM had a 2,048 MiB guest memory limit, for 48 GiB of configured guest memory across 24 browsers on a 24 GiB Mac.
