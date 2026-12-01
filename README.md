# unikernel-browser

Boot the Linux arm64 build of ungoogled Chromium in a Solo5/HVT guest on Apple Silicon. The project packages the browser, its runtime libraries, and a local page into a root disk. The sibling Kykeon project supplies the unikernel that loads the browser ELF. No model account or web connection is needed to run the fixture.

## Build and run

Use an Apple Silicon Mac with Apple Container running and a built sibling Kykeon checkout with its Solo5 opam switch. Set `KYKEON` to an absolute checkout path to use a different location. Building downloads the browser and Debian runtime packages.

```sh
scripts/build
scripts/run version
scripts/test linux
scripts/test guest
```

The build produces `_build/browser.hvt` (the Kykeon kernel) and `_build/rootfs.tar` (the browser payload). Run `scripts/run` to boot headless Chromium directly or `scripts/run --trace` to see guest system calls.

The [upstream arm64 portable release](https://ungoogled-software.github.io/ungoogled-chromium-binaries/releases/linux_portable/arm64/156.0.8078.79-1) is pinned to 156.0.8078.79-1. The fetcher checks the archive against the published SHA-256. The build stages the browser executable unmodified. System libraries come from Debian trixie at build time.

## Bring-up status

| Check | Observed result |
|---|---|
| Chromium version in the Solo5 guest | Prints `Chromium 156.0.8078.79` and exits successfully |
| Headless DOM on Linux arm64 | Passes with the packaged payload and Chromium's default sandbox settings |
| HTTPS on Linux arm64 | The packaged browser fetched `https://example.com/` and returned the Example Domain page with certificate verification enabled |
| Headless DOM under Kykeon | Fails during Chromium sandbox initialization with `No usable sandbox!` |

The DOM test opens [calc.html](fixtures/calc.html), where JavaScript computes a value and inserts it into an initially empty output element. Both runners require a successful exit and the serialized element `<output>42</output>`. The Linux control uses a non-root process in a fresh network namespace. The guest uses the offline HVT launcher.

The initial guest trace reached the browser zygote host on an HVT from the local Kykeon checkout at `475a5ed`. An offline diagnostic run with the Chromium sandbox disabled also stopped before rendering. In that run, the profile singleton's `socket(AF_UNIX, SOCK_STREAM, 0)` returned `EAFNOSUPPORT`. The default runner keeps Chromium's sandbox settings intact. Supporting the sandbox startup path and Unix-domain stream sockets in Kykeon are the first identified runtime tasks.
