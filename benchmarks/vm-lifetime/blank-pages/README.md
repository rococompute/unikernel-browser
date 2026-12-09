# Concurrent Chromium blank pages on Apple Silicon

Each browser gets a separate dense Kykeon VM, a fresh profile, a guest IP, and its own DevTools port. The launcher keeps Chromium's usual sandbox flags. Every guest mounts the same read-only root filesystem. This benchmark invokes the browser launcher directly. Agora market admission, agent VMs, and the C12 desktop have separate resource costs.

On the 24 GiB Mac, all 24 VMs remained accessible for three minutes with preview capture enabled. Their combined VM and launcher footprint went from 10.74 GiB after launch to 13.00 GiB after 30 seconds and 14.59 GiB at three minutes. System swap usage stayed at its pre-test value of 6,566 MiB throughout that run. The result establishes a working count for blank pages over that interval. The upward memory trend matters for longer sessions. A separate navigation check opened the calculator in a new tab, evaluated 42, and received a JPEG distinct from the original blank frame. [Per-launch and hold measurements](preview.jsonl)

## Reproduce

Use the mounted package and local kernel described in the project README. Set `AGORA_COMPUTE_HVT` to the local browser tender if another Solo5 installation takes precedence. With a package containing the preview helper, run from the project root:

```sh
KYKEON_BROWSER_WATCH=1 python3 benchmarks/vm-lifetime/blank-pages/measure.py 24 --settle 180
```

The harness uses a temporary vmnet pool with one identity per requested guest. After each launch and during the hold it evaluates `document.URL` over every page WebSocket. With capture enabled it also requires a new JPEG from every guest during the hold. It removes the guests and temporary logs on exit. Omit the watch variable to measure CDP alone.

The JSON lines record the sum of macOS physical footprints by executable in the launched process groups. They also include system-wide swap in use, disk space and the free percentage reported by `memory_pressure -Q`. The footprint includes memory charged to the VM processes, which can include compressed memory. It does not capture every system-wide cost, such as filesystem cache, or measure all peaks between samples. Host disk space can change because of other work.

## Renderer startup

In four alternating batches of four blank CDP guests without capture, disabling Chromium's speculative spare renderer saved 50 MiB across the group, about 12.5 MiB per browser. The measurements used a four-second hold. A separate CDP test opened a new page on demand and evaluated the calculator's result. The launcher uses this setting for CDP sessions. [Paired measurements](renderer.csv)

## Disk and guest memory

The tested compressed volume was 183,233,177 bytes. A 36,635,728-byte kernel copy on local APFS brought the two deployment files to 209.7 MiB. The 394,952,704-byte root archive resides inside the mounted volume. None of these files needs a copy per browser. Keeping the build tree, downloadable inputs and build caches consumes additional disk space. Each VM had a 2,048 MiB guest memory limit, for 48 GiB of configured guest memory across 24 browsers on a 24 GiB Mac.
