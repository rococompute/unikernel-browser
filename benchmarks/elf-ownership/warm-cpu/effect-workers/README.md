# Effect worker calls during Chromium startup

Two instrumented Kykeon VMs recorded the closure entry point and runtime arity supplied to four Soma effect worker sites during launches 2 and 8. Each VM completed 16 fresh Chromium calculator processes. The fixed-capacity counter table reported zero overflows in all four measured windows. These are call counts. Instrumented elapsed times are excluded from performance comparisons.

In the second launch of the first VM, run_invoke called a provider 2.35 million times. Of its 2.35 million observed continuations, 506,194 resolved to the scheduler helper that wraps the continuation's result in Continue. The two loop workers called their step functions 1.07 million and 0.92 million times. Among the latter, 717,409 calls reached the closure for Kernel_runtime.browser_step. All recorded continuation and step arguments in that launch had arity one. The provider and continuation counts can differ when a provider raises or a call crosses the observation boundary. The diagnostic calls browser_effect_boundary with the updated successful init wait count immediately after the increment. Sites 0 and 1 are the invoke provider and continuation. Sites 2 and 3 are the loop and loop_then step functions. [Instrumentation](targets.patch) and [counts by launch, site and entry point](targets.csv)

## Calling one argument at a time

A diagnostic changed the call from `next value ()` to `(Sys.opaque_identity (next value)) ()` in run_invoke, or applied the same change to step in the two loop workers, or enabled both. The provider still runs before the continuation. The existing non-inlined run_invoke boundary remains in place. Control and the three settings differed in one word in the same binary. Stock is the separately built experimental ownership kernel with its regular discard cadences. Apple ran the same executable and calculator fixture.

| Setting | Median warm launch | Median instructions | Peak host footprint |
|---|---:|---:|---:|
| Control | 350.1 ms | 3.679 billion | 797.7 MiB |
| Invoke only | 345.8 ms | 3.649 billion | 799.0 MiB |
| Loop workers only | 342.1 ms | 3.652 billion | 797.6 MiB |
| Both | 343.3 ms | 3.606 billion | 791.3 MiB |
| Stock | 347.4 ms | 3.664 billion | 790.6 MiB |
| Apple Container | 207.8 ms | 1.774 billion | 704.3 MiB |

Each row summarizes three fresh VMs with one vCPU and 4 GiB. Each VM ran 16 Chromium processes, verified the JavaScript result and successful exit, and retained the new profiles. Time and instructions are medians over launches 2–16 within each VM, then across VMs. Memory is the median VM process lifetime peak observed through launch 16. Local compilation overlapped some short trials. An initial host counter read missed the VM at teardown. The affected trial was repeated and only the complete run is included. [Dispatch prototype](dispatch.patch) and [per-launch measurements](dispatch.csv)

## Synchronous scheduler actions

A second prototype specializes Kernel_runtime.advance, the helper identified by the callback counts. It enters a non-inlined worker, calls the provider, applies the existing continuation to the result and returns Continue. A third prototype executes nine synchronous scheduler actions in a tail-recursive loop. It retains the original path for other actions, including scopes, promises that require waiting, pauses and signal-handling boundaries outside those nine cases. Both are diagnostic changes to generated code.

| 16-launch series | Warm time | Instructions | Peak host footprint |
|---|---:|---:|---:|
| Advance, same-image control | 358.4 ms | 3.658 billion | 805.7 MiB |
| Advance, specialized | 339.9 ms | 3.635 billion | 792.7 MiB |
| Advance, stock | 341.7 ms | 3.645 billion | 804.5 MiB |
| Advance, Apple | 208.1 ms | 1.771 billion | 704.5 MiB |
| Synchronous loop, same-image control | 345.0 ms | 3.657 billion | 799.7 MiB |
| Synchronous loop, enabled | 340.4 ms | 3.553 billion | 797.0 MiB |
| Synchronous loop, stock | 342.7 ms | 3.663 billion | 794.4 MiB |
| Synchronous loop, Apple | 206.1 ms | 1.764 billion | 704.2 MiB |

Each row represents three VMs. The specialized advance control was 16.7 ms slower than stock in its own batch, so the matched-image improvement alone overstates the evidence for a deployable speedup. [Advance prototype](advance.patch), [advance trials](advance.csv), [synchronous loop prototype](drive.patch) and [synchronous loop trials](drive.csv).

## Sustained comparison

A separate series ran 64 Chromium processes per VM, reversing the order in the second round. Each configuration had two VMs and retained 64 new profiles in each. The synchronous loop removed about 106 million instructions per warm launch relative to stock. Its peak was 1.5 MiB higher in the first pair and 3.5 MiB lower in the second. The data support a small time saving and show little separation on memory.

| Kernel | Warm startup | Instructions | Peak host footprint |
|---|---:|---:|---:|
| Stock | 354.1 ms | 3.864 billion | 980.4 MiB |
| Both effect call sites split | 355.3 ms | 3.827 billion | 997.5 MiB |
| Specialized advance | 353.4 ms | 3.814 billion | 974.1 MiB |
| Synchronous loop | 349.4 ms | 3.758 billion | 979.4 MiB |
| Apple Container | 204.0 ms | 1.769 billion | 782.6 MiB |

All 640 calculators returned 42 and exited successfully. [Individual observations](sustained.csv)

## Checked scheduler and rendered frames

The [Soma scheduler change](chain.patch) groups up to four synchronous actions before returning to the regular interpreter. It uses Native.Invoke for each provider call. Scope, pause and await actions immediately return to the existing dispatch path. The original scheduler properties and five additional properties verified before extraction. The added checks cover exhausting the grouping budget, the three dispatch boundaries and the order of an increment followed by a register read. The guest passed the runtime, wait and two ELF checks with both the feature-capable and fallback tenders. Both generated-code candidates used for the frame test also passed those checks.

Three 16-launch VMs with the checked scheduler took 343.3 ms and peaked at 794.8 MiB. Stock took 337.0 ms and peaked at 787.0 MiB. Apple took 207.4 ms and peaked at 704.6 MiB. Grouping at the Soma program level raised the median instruction count from 3.656 to 3.670 billion. [Verified calculator runs](chain-short.csv)

For the headful workload, each VM booted once and started Xvfb and Chromium. The guest timer ran from the display launcher to pixel verification of both calculator digits. Elapsed time excludes VM creation and optional file preload. The memory measurement includes the VM process lifetime through the frame and teardown. Each configuration had six fresh VMs in rotated order on an Apple M4 Pro, macOS 26.6.1 and Apple Container CLI 0.1.0. Both platforms had one vCPU and 4 GiB. Apple fresh used naturally available host caches. The preloaded variant also read the browser, libraries and X11 data inside Linux before the timer.

| Configuration | Median time to verified frame | Median peak host footprint |
|---|---:|---:|
| Stock ownership kernel | 360.1 ms | 607.8 MiB |
| Both effect call sites split | 380.0 ms | 613.6 MiB |
| Synchronous loop | 362.1 ms | 605.5 MiB |
| Checked Soma scheduler | 509.2 ms | 631.8 MiB |
| Apple, fresh guest cache | 709.7 ms | 686.1 MiB |
| Apple, preloaded guest cache | 338.8 ms | 990.9 MiB |

Stock frame times ranged from 344 to 1,163 ms. These six observations per configuration characterize medians and expose substantial run-to-run variation. [Verified frame trials](frames.csv)

In an independent 64-launch repeat, the checked Soma scheduler took 358.7 ms and peaked at 993.0 MiB. The stock kernel took 352.2 ms and peaked at 1,003.0 MiB. Apple took 203.9 ms and peaked at 782.7 MiB. The checked policy saved 10.0 MiB at the median and added 6.5 ms per warm launch. [64-launch comparison](chain-sustained.csv)

A second headful series tested only stock Kykeon and the two Apple configurations, once in each of their six possible orders. All 18 fresh VMs rendered the expected digits. Kykeon measured 391.6 ms and 614.4 MiB. Fresh Apple measured 706.7 ms and 687.5 MiB. Preloaded Apple measured 333.8 ms and 991.0 MiB. The speed ordering repeated. The Kykeon gap to preloaded Apple grew from 6.3% in the first series to 17.3% in the second. [Balanced frame confirmation](frame-confirm.csv)
