# A browser session with 16 calculator tabs

One Chromium browser process and profile remained open while a driver opened, checked and closed 16 separate tabs in sequence. Each tab had to return the calculator's JavaScript result of 42 at the expected local file URL. Four fresh VMs per configuration used one vCPU, 4 GiB, cached images and no explicit preload. Command time includes VM creation through CLI exit. Headful time also includes Xvfb startup, final screenshot capture and shutdown. Peak is host VM process lifetime physical footprint. Subsequent-tab time is the median per VM from issuing the create request through verifying the DOM on tabs 2–16, followed by the median across VMs.

| Open calculator URL directly | Shipping Kykeon | Apple Container |
|---|---:|---:|
| Headless, entire session | 1,200 ms | 1,820 ms |
| Headless, peak | 608 MiB | 680 MiB |
| Headless, subsequent tab | 43.9 ms | 25.5 ms |
| Headful, entire session | 1,321 ms | 1,925 ms |
| Headful, peak | 656 MiB | 688 MiB |
| Headful, subsequent tab | 46.7 ms | 26.7 ms |

The headful configuration used Xvfb and Chromium's existing software-rendering flags `--disable-gpu --in-process-gpu` on both platforms. The latter runs GPU service code inside the browser process. All eight final screenshots in the shipping-Kykeon and Apple direct-URL comparison were byte-identical 1050×693 PNGs, and OCR read 42 in each. All four screenshots from the experimental ownership guest matched as well. The default X11 configuration and the separate `--disable-gpu`-only configuration passed DOM checks but produced fully transparent screenshots on Kykeon. Each Apple capture was opaque and readable. The default configuration also logged repeated GPU-process exits on Kykeon.

Opening the final URL in Target.createTarget avoids opening about:blank and issuing Page.navigate before evaluation. With the blank-tab route, the shipping guest took 1,383 ms headless and 1,551 ms headful, with subsequent tabs at 55.5 and 59.4 ms. Apple took 1,942 and 2,045 ms, with subsequent tabs at 34.2 and 34.8 ms. For the direct-URL headful batch, Kykeon's first full command took 2,062 ms and the other three took about 1.3 seconds. The median describes these short local sessions. A fresh Chromium process per page has a different crossover, documented in the [VM lifetime comparison](../README.md).

A separate instrumented headless blank-tab run measured the request and response intervals. Median subsequent-tab create, attach, navigate and evaluate intervals were 6.0, 18.3, 17.5 and 13.5 ms on shipping Kykeon. Apple measured 15.1, 4.5, 5.4 and 8.0 ms. Each interval includes browser work, scheduling and pipe communication. A direct-URL launch lets navigation start before attachment and eliminates a command round trip.

[VM measurements and screenshot hashes](sessions.csv) and [per-tab data](tabs.csv) include the experimental ownership guest. The `live-browser` rows are the headless blank-tab baseline. `x11-session`, `x11-software` and `x11-inproc` are the three rendering configurations above, `tab-stages` adds stage timers, and `direct-tabs` and `direct-x11` open the calculator directly.

To reproduce a driver, compile [pipe-driver.c](pipe-driver.c) with Zig targeting static aarch64-linux-musl. The [X11 change](x11.patch) starts Xvfb, waits for display readiness and captures the last tab via Page.captureScreenshot. Add the two software-rendering flags above for the verified headful configuration. Apply the [direct-URL change](direct-url.patch) for either direct-URL test, or the [stage timers](stages.patch) to the blank-tab driver. Install the same binary in both images as /batch-driver and invoke it with argument 16. The timed driver uses Chromium's local DevTools pipe.
