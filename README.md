# unikernel-browser

Boot the Linux arm64 build of ungoogled Chromium in a Solo5/HVT guest on Apple Silicon. The project packages the browser, its runtime libraries, and a local page into a root disk. The browser kernel relinks the prepared Kykeon sources with guest-local syscall support in [soma/browser_syscall.soma](soma/browser_syscall.soma). No model account or web connection is needed to run the fixture.

## Build and run

Use an Apple Silicon Mac with Apple Container running and a built sibling Kykeon checkout with its Solo5 opam switch. The browser requires Kykeon commit `94bfa1e` or a later revision containing the root disk factory. After updating Kykeon, run `make -C ../kykeon/unikernel soma-products` to regenerate its kernel sources. The browser build also uses the sibling Soma compiler at `../soma/_build/install/default/bin/soma`, or the executable specified by `SOMA`. Set `KYKEON` to an absolute checkout path to use a different location. Building downloads the browser and Debian runtime packages.

```sh
scripts/build
scripts/run version
scripts/test linux
scripts/test guest
```

To build the x86_64 Chromium root disk on an x86_64 Linux machine with Docker,
run the following command. Set `CONTAINER_ENGINE=podman` to select Podman.

```sh
scripts/build --rootfs-only x86_64
```

The build writes `_build/x86_64/rootfs.tar` with the pinned x86_64 Chromium
release, its ELF interpreter, Debian amd64 libraries, and the same fixtures
as the arm64 disk. To build and exercise the native x86_64 Solo5 process loader
on an x86_64 Linux runner with KVM and a built Solo5 checkout:

```sh
SOLO5=/absolute/path/to/solo5 scripts/build-kernel --x86_64-loader
KYKEON_HVT=/absolute/path/to/solo5-hvt scripts/test x86_64-loader
KYKEON_HVT=/absolute/path/to/solo5-hvt scripts/test x86_64-dom
```

On the x86_64 Solo5 virtio backend, the packaged Chromium starts its sandboxed
zygote and renderer processes and computes `<output>42</output>` from
`file:///fixtures/calc.html`. The guest exits successfully. The two commands
above run the version and DOM checks on an HVT host.

`SOLO5=/absolute/path/to/solo5 scripts/build-kernel --x86_64-net` builds
`_build/x86_64/browser-net.hvt` with a Solo5 Ethernet device named `service`.
The build fetches the pinned lwIP sources or uses the checkout specified by
`LWIP`. With a DHCP-enabled Ethernet attachment, the boot argument
`net-probe yev.bar` requests a lease and resolves the hostname inside the guest.
The x86_64 Chromium launcher requests 2048 MiB. Both the fixture renderer and the HTTPS renderer completed with that grant on the Windows runner. The network image also runs Chromium with its regular TLS verification. The
guest obtains its DNS resolver from DHCP. Use `web-dom https://yev.bar/` to
print the page or `web-cdp 9222 - watch https://yev.bar/` with a watcher disk
to emit C12 screencast frames. A dash limits CDP to guest loopback. A peer
IPv4 address grants that specific peer access on the selected CDP port.
The packaged x86_64 watcher uses static PIE to load in the guest user address space.

For managed CDP sessions, Agora chooses the host and uses the browser kernel,
root disk and viewer helper for that host's architecture. The default is
automatic placement. An explicit `AGORA_TARGET_HOST` gives that host first
preference. Set `BROWSER_IMAGE` or `BROWSER_ROOTFS` to pin custom artifacts.

For example, on a macOS coordinator with Windows registered, this requests
Windows first and opens the site in the browser guest:

```sh
AGORA_TARGET_HOST=windows AGORA_COMPUTE_HVT="$(cd ../agora && pwd)/scripts/compute-hvt" \
  BROWSER_START_URL=https://yev.bar/ scripts/run --host-access viewer cdp
```

The coordinator must have both x86_64 artifacts in
`_build/x86_64/`. To verify DOM output on the same runner, run
`scripts/test x86_64-web` with the same compute environment. Both paths were
verified on Windows through WSL2/KVM. The DOM test returned the site title and
exited successfully, and the local C12 participant viewer displayed the
guest's styled 1280 × 713 frame.

On macOS, `scripts/run https https://example.com/` prints the rendered document from inside the guest. Interactive CDP sessions use the same public IPv4 web access. HTTPS uses Chromium’s normal certificate verification. Set `KYKEON_GATEWAY` to your shared vmnet gateway if it differs from `192.168.105.1`. Set `BROWSER_PUBLIC_WEB=0` to run CDP with the original network restrictions. Use `scripts/test guest-web` for a guest-side smoke test or `scripts/test-cdp --public-web` to exercise both a local fixture and public HTTPS.

For a standalone host viewer on macOS, run `scripts/run --host-access viewer cdp`
and open the printed viewer URL. Use `scripts/run --host-access devtools cdp`
for local CDP discovery and WebSocket control. The local port is allocated
per session. On macOS, `scripts/test-cdp --public-web`
checks the loopback relay with a fixture and a public HTTPS page.

For a 2 GiB guest, build the dense kernel from the same prepared sources and use it with the existing Chromium root filesystem:

```sh
scripts/build-kernel --dense
export BROWSER_IMAGE="$PWD/_build/browser-dense.hvt"
scripts/run
scripts/test-cdp
```

The launcher requests 2,048 MiB for this image. `BROWSER_MEMORY_MIB` overrides that request. The kernel starts at 1,792 MiB and retains the compact build’s 1,534 MiB application arena by reserving 254 MiB for private frames. Pages that need more private frames can exhaust this smaller pool. The CDP build was tested with Kykeon `f972a1e`. Two simultaneous Linux arm64 guests shared a 4,096 MiB runner budget. Both opened the calculator and answered JavaScript evaluations over separate DevTools WebSockets while both sessions were open.

On macOS, `scripts/package-macos browser.dmg` packages the dense kernel and its root filesystem as a compressed, read-only volume. It includes Kykeon's preview helper when the helper has been built. Keep the root filesystem on the mounted volume and copy the kernel to local APFS once. In a four-browser blank-page test this used about 52 MiB less physical footprint per tender than launching the identical kernel directly from the disk image. With the default volume name and dense kernel, run:

```sh
hdiutil attach -readonly -nobrowse browser.dmg
mkdir -p "$HOME/Library/Caches/unikernel-browser"
export BROWSER_IMAGE="$HOME/Library/Caches/unikernel-browser/browser-dense.hvt"
cp /Volumes/UnikernelBrowser/browser-dense.hvt "$BROWSER_IMAGE"
export BROWSER_ROOTFS=/Volumes/UnikernelBrowser/rootfs.tar
scripts/test-cdp
```

The rebuilt macOS package ran 32 separate dense guests together on a 24 GiB Apple Silicon Mac. After three minutes on blank pages the combined VM and launcher footprint was 13.98 GiB. Every guest answered JavaScript over CDP and returned a changed preview after a page update. The footprint then measured 14.09 GiB. Swap usage stayed at the pre-test value. The benchmark invoked the browser launcher directly and supplied 32 vmnet identities. [Measurements and reproduction](benchmarks/vm-lifetime/blank-pages/README.md)

If an installed Solo5Compute runtime takes precedence, set `AGORA_COMPUTE_HVT="$PWD/_build/solo5-hvt"` in the launch environment to use the tender built with this checkout. Use the same environment when starting Agora. Detach the volume with `hdiutil detach /Volumes/UnikernelBrowser` after all sessions exit. Packaging creates a deployment artifact and retains the original build inputs.

The build produces `_build/browser.hvt` (the browser kernel) and `_build/rootfs.tar` (the browser payload). Run `scripts/run` to boot headless Chromium directly or `scripts/run --trace` to see guest system calls. The headless DOM launcher disables the two address-bar popup features so Chromium can load the requested document without initializing those invisible views. The disposable headless fixture also disables Chromium’s GPU shader disk cache. Each VM starts with a new profile and discards it at exit. The Apple Container comparison uses the same flags.

On macOS, when the companion Solo5 checkout is present at `../solo5-mac/solo5`, the build also compiles its HVT tender into `_build/solo5-hvt`. Set `SOLO5_SOURCE` to use a different Solo5 checkout. Run `scripts/build-tender` to rebuild just the tender. The launcher prefers this local binary, falls back to the installed tender, and accepts an explicit path via `KYKEON_HVT`. On macOS the launcher requests a read-only view of the root archive. On Apple Silicon the tender can map this immutable file above the configured RAM when it fits below the 4 GiB MMIO boundary. Browsers on the same host can read pages from the same backing file. Set `SOLO5_HVT_EXTERNAL_ARCHIVE=0` to use the in-RAM mapping path. The browser reads from it directly and can execute page-aligned ELF segments in place. When the whole archive cannot fit, the browser launcher enables a 4 MiB window. The tender maps aligned 64 KiB portions of the file on first access, and the guest uses ordinary block reads for pages outside that window. Older tenders retain their existing block-read fallback.

The launcher uses 4 KiB root-disk sectors and selects a smaller sector for older archives that require it. The archive is padded to 32 KiB. The HVT reader batches contiguous sectors into requests of up to 4 MiB when loading an executable.

The [upstream arm64 portable release](https://ungoogled-software.github.io/ungoogled-chromium-binaries/releases/linux_portable/arm64/156.0.8078.79-1) is pinned to 156.0.8078.79-1. The fetcher checks the archive against the published SHA-256. The build stages the browser executable unmodified. System libraries come from Debian trixie at build time.

The browser-specific guest logic lives in the `soma/` directory. The kernel build verifies those sources and the browser's overlays on Kykeon's Soma policies, then links their extracted OCaml. The C and AArch64 sources in `runtime/` provide the low-level guest primitives. Chromium itself comes from the pinned upstream C++ build.

After changing the runtime, run `scripts/build-kernel` to relink just the HVT.
It builds in a private copy under `_build/kykeon`. Run `scripts/test-runtime`
with Zig on the host to cross-compile and boot a small Linux arm64 syscall
test in the Solo5 guest. It checks the exception level in signal frames from
both a parent and a forked child. It also exercises two processes exchanging bytes over a
pathname socket, EOF, stale socket paths, and the error returns Chromium
uses to detect namespace and IPC support.

## Test Xvfb in Solo5

After building the kernel, run `scripts/test-xvfb`. Apple Container stages the Debian arm64 display payload. Solo5 runs both the X server and its Xlib client. The client opens display `:0` over a guest-local pathname socket, maps a window on a 640×480 24-bit screen, draws a white rectangle on black, and reads back pixels of both colors. Xvfb terminates after the client disconnects. The test checks the guest exit status and saves the display payload as `_build/xvfb.tar`.

## Compare browser compatibility

On Apple Silicon, run `scripts/build`, `scripts/test-xvfb`, then `scripts/test-compat` with Python 3.11+ and Pillow. The first compatibility run builds fixture tools in Debian using Apple Container. Use `scripts/test-compat --reuse-image` to repeat the comparison offline with that image. Rerun preparation after changing the fixture or rebuilding either root archive.

Each platform serves the same DejaVu Sans file over its own isolated loopback connection. A page, a same-origin iframe, and a dedicated worker load the font and paint the same text. The runner compares font inventory, load status, measured width, painted pixel count, and a digest of the full canvas pixels. It also checks the captured page pixels against Linux, including the visible completion border. Headful runs capture the 1024×768 Xvfb screen. Headless runs use Chromium's software compositing configuration (`--disable-gpu --in-process-gpu --disable-software-rasterizer`) and capture a PNG through Chromium. Both modes exercise default sizing and an explicit 800×600 window without a debugging pipe.

Each case saves a PNG, console log and JSON in `_build/compat/<platform>-<mode>-<size>/`. The JSON records the browser version, repository revision, image digest, launch attempt, page response, viewport, device scale and capture dimensions. The Solo5 cases also record the kernel digest. `_build/compat/comparison.json` lists comparisons that ran and any differing fields. A failed launch, missing report, blank frame or mismatch fails the command.

Use `scripts/test-compat --upstream` to add two unmodified [Web Platform Tests](https://github.com/web-platform-tests/wpt/tree/aa88367bab5a46e2064e198fe0c18f6623771cdc/css/css-font-loading) covering invalid font data and the font-loading event constructor, plus [BotD](https://github.com/fingerprintjs/BotD) 2.0.0. Preparation fetches and checksums the pinned assets. `scripts/test-compat --upstream --reuse-image` repeats those checks offline. Results go to `_build/compat/upstream-results/`. WPT assertions are pass criteria. BotD runs on loopback with monitoring disabled and records its classification as a diagnostic.

On the Apple M4 Pro with Chromium 156.0.8078.79, all eight cases passed. All three contexts measured the fixture text at 213 CSS pixels and painted 1,664 nontransparent pixels. Viewport RGB digests matched Linux in every case. With an explicit 800×600 headful window, the page viewport was 800×513 and the screenshot captured the 1024×768 Xvfb screen. The three upstream assertions passed on every launch. BotD classified both headless runs on each platform as headless Chrome and returned `bot: false` for the headful runs.

## Measuring startup

[VM lifecycle measurements](benchmarks/vm-lifetime/README.md) include startup and teardown for batches of fresh Chromium processes. [Browser session measurements](benchmarks/vm-lifetime/browser-session/README.md) cover opening 16 tabs in one Chromium process, with headless DOM and headful screenshot checks.

Run `scripts/test guest-text` on a freshly built image to check page text layout and canvas glyph pixels. The [headful PixelScan screenshot](screenshots/solo5-xvfb-pixelscan.png) shows the live result banner and detail labels at 1440×1200 on the guest Xvfb display.

For headful screenshot and headless DOM timings, host memory peaks, and minimum tested VM sizes, see the [time and memory comparison](benchmarks/display-memory.md).

Run `scripts/bench-startup` on the Apple Silicon host after building the browser. It rotates through five trials per case using a new guest, a fresh profile, the same Chromium binary and the offline JavaScript fixture. Timing starts at browser launch and includes shutdown. VM boot, Linux archive extraction and cache preparation are outside the measurement. Each run must render `42` and exit successfully. To measure how much of the gap is already present when Chromium prints its version and exits, run `scripts/bench-startup --workload version` with the same cache controls.

The two Apple Container cases use one vCPU and 4 GiB of memory. In `resident`, Linux has just extracted the browser. In `evicted`, the benchmark asks Linux to discard file pages for the browser, libraries, shared data and fixture. It checks the entire Chromium executable with `mincore` before timing either case. The host filesystem cache can stay warm in all three cases.

At commit `538b62f`, Kykeon ran the sandboxed JavaScript fixture within 10% of resident Apple Container in two consecutive runs on an Apple M4 Pro. Each row gives the median of nine fresh launches per case, measured with `scripts/bench-startup --runs 9`.

| Run | Kykeon / Solo5 | Apple Container, resident | Apple Container, evicted | Gap vs. resident |
|---|---:|---:|---:|---:|
| First | 400 ms | 366 ms | 833 ms | 9.3% |
| Repeat | 394 ms | 364 ms | 803 ms | 8.2% |

Three changes reduced work during launch. Indexing guest memory ranges saved a median 14.7 ms over 15 paired launches. Traversing memory pieces directly saved 10.1 ms over 13 pairs. Reusing a pathname across namespace checks in the same syscall saved 7.9 ms over 13 pairs. Each comparison used the preceding Solo5 build as its baseline.

### Earlier measurements

On an Apple M4 Pro at commit `fade8d3`, median launch-to-exit times for the offline fixture were:

| Trials per case | Kykeon / Solo5 | Apple Container, resident | Apple Container, evicted |
|---|---:|---:|---:|
| 11 | 515 ms | 348 ms | 789 ms |
| 9 (repeat) | 514 ms | 350 ms | 802 ms |

Across the 20 trials per case, Kykeon took 47.6% longer than resident-cache Linux. That build used a 1,024-step scheduler quantum and a 16 MiB OCaml nursery. The longer quantum improved startup throughput. In a separate pipe test where the parent kept issuing syscalls after writing, median time from the write to the child running increased from 0.30 ms to 1.35 ms (seven trials per build).

At commit `737e7c1`, the browser reads directly from the immutable root archive, batches unchanged file-backed page mappings at fork, and checks mapping coverage before sorting reservations. Two further runs on the M4 Pro gave these median launch-to-exit times:

| Trials per case | Kykeon / Solo5 | Apple Container, resident | Apple Container, evicted |
|---|---:|---:|---:|
| 9 | 507 ms | 374 ms | 816 ms |
| 9 (repeat) | 521 ms | 380 ms | 836 ms |

Across these 18 trials per case, Kykeon took 515 ms versus 379 ms for resident-cache Linux, a 35.9% gap. The Linux baseline varied between benchmark sessions. In a same-session comparison rotating the old and new Solo5 builds, the archive and fork changes together saved a median of 31 ms across 11 paired launches.

Shortening the browser guest's scheduling quantum from 1,024 to 640 steps saved a median 26 ms across nine paired launches on the M4 Pro. In a separate seven-trial pipe test, median time from a busy parent's write to its child running fell from 1.49 ms to 0.89 ms. The 640-step build produced these startup medians with the same sandbox and JavaScript fixture.

| Trials per case | Kykeon / Solo5 | Apple Container, resident | Apple Container, evicted |
|---|---:|---:|---:|
| 9 | 519 ms | 438 ms | 892 ms |
| 9 (repeat) | 550 ms | 445 ms | 899 ms |

## Bring-up status

| Check | Observed result |
|---|---|
| Chromium version in the Solo5 guest | Prints `Chromium 156.0.8078.79` and exits successfully |
| Headless DOM on Linux arm64 | Passes with the packaged payload and Chromium's default sandbox settings |
| HTTPS on Linux arm64 | The packaged browser fetched `https://example.com/` and returned the Example Domain page with certificate verification enabled |
| Pathname Unix stream sockets in Solo5 | Two guest processes pass bind/listen/accept, bidirectional I/O and EOF checks |
| User namespace probe in Solo5 | Chromium creates a child, maps its IDs, drops capabilities, enters a nested user namespace and reaps the child successfully |
| Zygote handshake in Solo5 | Chromium accepts the boot and ready messages with their sender PIDs. The zygote receives child-launch requests with guest file descriptors |
| Headless DOM in Solo5 | Passes offline with Chromium’s default sandbox settings. The serialized DOM contains `<output>42</output>` and Solo5 exits 0 |

The DOM test opens [calc.html](fixtures/calc.html), where JavaScript computes a value and inserts it into an initially empty output element. Both runners require a successful exit and the serialized element `<output>42</output>`. The Linux control uses a non-root process in a fresh network namespace. The guest uses the offline HVT launcher.

Previously the browser kernel returned `EINVAL` for
`clone(CLONE_NEWUSER | SIGCHLD)`, and Chromium terminated with
`No usable sandbox!`. The guest now supports a restricted single-ID user
namespace. The runtime regression checks that the parent keeps its IDs,
mapping writes are one-shot, and the child retains its namespace and
`no_new_privs` across ELF exec.

With the default sandbox enabled, the browser receives the 12-byte zygote boot
packet with 32 bytes of ancillary data carrying the sender's credentials.
The runtime probe verifies that the sender sees PID 1 in its own PID namespace
and that its parent receives the outer PID. It also checks that a
`CLONE_FS` helper's root change restricts subsequent path lookups by its parent.

The zygote retains `CAP_SYS_ADMIN` within its guest user namespace so it can
create a PID namespace per child. The init process and forked zygote
synchronize on a Unix stream socket. The browser receives the 10-byte ready
message from the forked zygote, then sends launch requests with
`SCM_RIGHTS` over a sequenced-packet socket. The runtime tests check that a
transferred descriptor works after the sender closes its copy and that
`waitid` reports the child's namespace PID and exit status. See Chromium's
[namespace sandbox setup](https://chromium.googlesource.com/chromium/src/+/refs/tags/156.0.8078.79/sandbox/policy/linux/sandbox_linux.cc)
and [zygote host handshake](https://chromium.googlesource.com/chromium/src/+/refs/tags/156.0.8078.79/content/browser/zygote_host/zygote_host_impl_linux.cc).

The [browser kernel patch](runtime/el0.patch) runs Linux programs at AArch64
EL0 and the Kykeon kernel at EL1. Guest page tables grant EL0 access only
to guest memory. The [private frame allocator](runtime/private-frames.patch) reserves roughly
one quarter of the Solo5 guest RAM for demand-paged memory and fork
copy-on-write faults. On the standard guest, the low allocator has 2,302 MiB
and the frame pool has 766 MiB. EL0 page tables give each process access to
its mapped frames at their virtual addresses. The physical addresses of
those frames have no EL0 identity mapping.

The runtime probe maps the same high virtual page independently in a parent
and child, synchronizes their writes through pipes, and checks both values.
It also checks that 512 successive children can allocate a fresh zeroed page
and exit without exhausting the pool.

Chromium runs as the upstream C++ binary. The guest's [Soma frame walker](soma/browser_frames.soma)
walks the parent mappings at fork. The [C frame allocator and page-table code](runtime/shared_frames.c)
keeps one immutable copy of identical eligible 4 KiB pages across live snapshots. For large executable ELF segments, a snapshot can refer to a full page in the mounted root archive by its byte offset. For a fresh position-independent executable, the loader can defer one large read-only data segment and one large code segment. It reads partial pages at each boundary. Full pages use the immutable archive view when aligned, or the block pager on first access. Forks inherit pending file offsets and read-only frames, and take snapshots of pages whose contents have changed. Keep the mounted archive immutable for the lifetime of the guest.
It compares all bytes before sharing a frame. Children map these frames read-only and
take private copies on write. Destroying an address space releases its snapshot references.

In two traced runs with the same 766 MiB frame pool, the amount free immediately
after the zygote reaper fork rose from 112 MiB to 420 MiB. The subsequent
utility-process fork, which previously returned `ENOMEM`, completed with
388 MiB free. These figures measure free space in the guest frame pool.
The runtime probe exercises sibling writes, a kernel read into a child buffer,
and reclamation across 784 MiB of successive nonzero snapshots.

After chroot, Chromium reopens its retained `/proc` directory descriptor
with `openat(proc_fd, ".", O_DIRECTORY | O_CLOEXEC)` and checks
`self/task/` relative to the new descriptor. The guest regression covers
both operations and verifies that walking out through `..` remains denied.

Chromium now lowers its guest `RLIMIT_DATA`, starts worker threads, and
uses epoll, eventfd and nonblocking Mojo sockets. The network service can
re-execute the browser through `/proc/self/exe`.

V8 protects its data tables with multi-page `mprotect` calls and reserves
virtual address space for generated code. Mojo passes shared-memory
descriptors over Unix sockets. The guest maps the same backing at distinct
virtual addresses and checks the access mode of descriptors received by a
sandboxed child. On AArch64, V8 can read the cache line size and synchronize
newly generated instructions. Chromium's synchronization library can read
the virtual counter from EL0. The kernel publishes an arm64 Linux vDSO through
`AT_SYSINFO_EHDR`. Chromium can read `CLOCK_MONOTONIC` directly during a
five-millisecond scheduling window. A clock-polling thread returns to the
syscall path when that window expires, allowing other threads to run.

Full renderer isolation also requires enforcing ownership across the remaining
low identity mappings and implementing network namespaces.

## License

Rococompute's code is licensed under the [MIT License](LICENSE). The Arm AArch64 memset implementation carries its [own license](runtime/aarch64/LICENSE.memset).
