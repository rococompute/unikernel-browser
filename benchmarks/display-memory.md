# Chromium time and memory on Apple M4 Pro

At revision `a87c490`, a fresh Kykeon/Solo5 guest took a median 828 ms to produce a verified screenshot. Apple Container took 720 ms in a fresh Linux VM and 338 ms when the guest had preloaded browser and display files. The same host ran all three cases with one vCPU, 4 GiB of configured VM RAM, a fresh browser profile, and the same arm64 ungoogled Chromium 156.0.8078.79 binary.

| Workload | Platform and storage state | Median time | Median peak VM-process footprint | Median peak sampled VM-process RSS |
|---|---|---:|---:|---:|
| Xvfb screenshot | Kykeon / Solo5, read-only root archive | 828 ms | 677 MiB | 909 MiB |
| Xvfb screenshot | Apple Container, fresh VM | 720 ms | 685 MiB | 965 MiB |
| Xvfb screenshot | Apple Container, files preloaded | 338 ms | 989 MiB | 1,600 MiB |
| Headless DOM | Kykeon / Solo5, read-only root archive | 412 ms | 564 MiB | 783 MiB |
| Headless DOM | Apple Container, fresh VM | 833 ms | 689 MiB | 984 MiB |
| Headless DOM | Apple Container, files preloaded | 423 ms | 981 MiB | 1,586 MiB |

## Measurement

The screenshot clock starts just before the guest launches Xvfb. An Xlib client waits for the page to paint, reads the entire 800×600 X11 root window and verifies the seven segments of each digit in the JavaScript calculator result. The timer stops after that check. Both guests used `--ozone-platform=x11 --disable-gpu --in-process-gpu`. PNG encoding, host export, VM boot, and browser shutdown are outside this measurement.

The headless clock covers Chromium launch through exit. Each sample must return the serialized DOM containing `<output>42</output>` and exit successfully. This case uses the original headless fixture and Chromium flags. The two workloads have different end points.

The host rotated case order across seven screenshot trials and five headless trials per case. Every trial booted a fresh guest. The Linux image contained the payload before boot. The preloaded Linux case read Chromium and library files before the timer, plus Xvfb and keyboard data for the screenshot. Guest file cache and any host caching are reflected in the results. The fresh Linux case made no explicit preload or eviction request.

Memory came from three additional launches per case to keep the sampler out of the timing trials. The host polled macOS `proc_pid_rusage` for the Solo5 HVT process or the new Virtualization.framework VM process. Footprint is the largest observed lifetime peak reported by macOS. RSS is the highest sampled resident size. Both cover the VM process, including preparation and guest startup. Shared host services, auxiliary launcher processes and independently charged filesystem cache are outside the accounting. These figures measure the short fixture workload. Long-running browsing and multiple tabs may have different peaks.

## Configured VM memory

The screenshot passed at **3,296 MiB** on Solo5 and **288 MiB** on Apple Container with no preload. Both passed on three launches at their respective settings and failed three launches one 32 MiB step lower. A separate instrumented run at those passing limits took 939 ms on Solo5 and 1,414 ms on Apple Container. Solo5 reported an out-of-memory exception at 3,264 MiB. The 256 MiB Linux runs failed to produce the required pixels, and logged V8 out-of-memory errors.

The headless DOM workload passed at 3,232 MiB on Solo5 and 288 MiB on Apple Container, each on three launches. The next lower settings were 3,200 MiB on Solo5, which failed, and 256 MiB on Linux, which timed out on all three launches.

Kykeon's current guest manifest reserves almost 3 GiB of address space below the kernel, whose text begins at `0xc0000000`. This layout helps explain why Solo5 requires a large configured VM even though the host charges a much smaller physical footprint. Capacity figures are the smallest verified settings at 32 MiB resolution for this build and workload.

The [individual trials](display-memory.csv) include plain timings, instrumented runs, and capacity checks.

## Smaller Solo5 layout

The optional compact build moves kernel text from 3 GiB to 2 GiB and reduces the low guest memory grant by the same 1 GiB. At **2,816 MiB** of configured VM memory, the screenshot passed three times with a median host footprint of **678 MiB**. At **2,272 MiB**, it also passed three times, but the median host footprint rose to **1,007 MiB**. A 2,240 MiB run failed. The 2,816 MiB configuration also passed the runtime suite and headless JavaScript fixture. These checks cover the offline fixtures, not a multi-tab session.

The HVT tender can map the 548 MiB screenshot archive directly when it fits above the kernel with room for the guest heap. At 2,272 MiB that mapping cannot fit. The fallback uses block reads, and the measured host footprint is higher. Lowering kernel text to 1,536 MiB in another trial left only 1,150 MiB in the low Linux allocator after the private frame reservation. The dynamic loader failed to map a shared library in the zygote process.

To build the compact image and run the offline headless fixture on Apple Silicon from the repository root:

```sh
scripts/build-kernel --compact
SOLO5_HVT_READONLY_BLOCK=rootfs opam exec --switch=kykeon -- \
  solo5-vmnet --mode=host --isolate -- _build/solo5-hvt \
  --mem=2816 --block:rootfs=_build/rootfs.tar --block-sector-size:rootfs=4096 \
  -- _build/browser-compact.hvt --ipv4-only=true --cwd=/home/browser \
  --env=HOME=/home/browser --env=LANG=C --stdin-null --console=raw --timeout=60 \
  '--cmd=/opt/chromium/chrome\ --headless\ --user-data-dir=/tmp/browser-profile\ --dump-dom\ file:///fixtures/calc.html'
```
