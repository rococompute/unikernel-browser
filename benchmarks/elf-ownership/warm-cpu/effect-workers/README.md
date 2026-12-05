# Effect worker calls during Chromium startup

Two instrumented Kykeon VMs recorded the closure entry point and runtime arity supplied to four Soma effect worker sites during launches 2 and 8. Each VM completed 16 fresh Chromium calculator processes. The fixed-capacity counter table reported zero overflows in all four measured windows. These are call counts. Instrumented elapsed times are excluded from performance comparisons.

In the second launch of the first VM, run_invoke called a provider 2.35 million times. Of its 2.35 million observed continuations, 506,194 resolved to the scheduler helper that wraps the continuation's result in Continue. The two loop workers called their step functions 1.07 million and 0.92 million times. Among the latter, 717,409 calls reached the closure for Kernel_runtime.browser_step. All recorded continuation and step arguments in that launch had arity one. The provider and continuation counts can differ when a provider raises or a call crosses the observation boundary. [Counts by launch, site and entry point](targets.csv)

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
