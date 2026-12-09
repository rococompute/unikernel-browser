# System calls on warm Chromium launches

Two fresh one-vCPU, 4 GiB VMs per platform ran two fresh-profile Chromium processes each. All eight launches verified the calculator result and successful browser exit. The second launch had warmed browser files. The workload and Chromium options came from the same static guest driver. Kykeon used the experimental ownership kernel, the 1,280-trap first child turn and the original distribution libraries. Both browsers ran with isolated networking. The tracer observes the application and its children.

Apple used Debian arm64 strace 6.13+ds-1 with syscall numbers and child following. Kykeon used its syscall logger. Counts below span the second launch, from the driver's resume message through its verified completion message. They count numeric syscall returns. The parser includes resumed Linux calls, excludes its unfinished entry records and excludes Kykeon's separate blocked records. Signals and calls that terminate without a numeric return are outside this count. The interval includes driver bookkeeping. Neither trace supplies ordinary browser timing.

| Numeric returns during launch 2 | Kykeon VM 1 / 2 | Apple VM 1 / 2 |
|---|---:|---:|
| All recorded syscalls | 34,869 / 34,809 | 37,035 / 36,795 |
| futex | 2,474 / 2,450 | 6,730 / 6,733 |
| epoll_pwait | 4,466 / 4,412 | 4,122 / 4,079 |
| recvmsg | 2,100 / 2,090 | 1,367 / 1,370 |
| getrandom | 1,398 / 1,412 | 438 / 432 |
| gettimeofday | 830 / 830 | 0 / 0 |
| Successful clone or clone3 | 113 / 113 | 114 / 113 |

Apple used both clone ABIs. Counting only clone would miss 60 and 59 successful Linux clone3 calls. Kykeon's ten clone3 calls in each VM returned ENOSYS. The additional Kykeon epoll calls also produced events. It recorded 2,384 and 2,362 zero results against Apple's 2,452 and 2,440. These observations distinguish call mix from total count. [Counts and errors by arm64 syscall number](warm-returns.csv)

Kykeon getrandom returned 32 bytes on 879 and 880 calls versus 10 and 12 on Apple. The 48-byte counts were 64 in both Kykeon guests and 63 and 61 on Apple. The measurements record only the number of bytes returned. [Return-length counts](random-lengths.csv)

## Cross-checks with less tracing

On Kykeon, a kernel counter at the return from guest code counted arm64 syscall entries during 16 launches in each of two VMs. It printed counters after the driver verified each result. Warm medians within each VM were 875 and 877 requests for 32 random bytes, 830 and 831 gettimeofday entries, 2,307 and 2,292 futex entries, and 2,066 and 2,077 recvmsg entries. For 32-byte randomness requests, the most frequent program-counter and return-address pair accounted for a median of 540 and 543 requests. This describes a numerical address pair in the guest and does not identify a particular library. [Per-launch entries](kykeon-traps.csv) and [random request sizes](kykeon-random-sizes.csv)

Two more Apple VMs used strace's seccomp filter to intercept just the selected syscall numbers and the driver's output. The second launches recorded 9 and 7 getrandom returns of 32 bytes, zero gettimeofday returns, 4,346 and 4,447 futex returns, and 1,113 and 1,045 recvmsg returns. The randomness and time differences persisted. The futex and receive counts changed substantially with the observer, so their exact excess in ordinary startup remains uncertain. [Filtered Apple counts](apple-filtered.csv)

## Which libc calls actually enter the kernel?

The same dynamically linked arm64 program enumerated the function symbols in the vDSO supplied to its process. Apple Linux exported clock_gettime, clock_getres, gettimeofday and getrandom. Kykeon exported clock_gettime. Each VM then made 128 checked calls through each of four paths. On Apple, libc completed all 128 gettimeofday calls and all 128 requests for 32 random bytes without a matching syscall during those loops. Explicit syscalls entered Linux 128 times each. On Kykeon, both libc loops and both explicit loops entered the kernel 128 times. This verifies a difference in how the same application ABI runs on the two platforms. It does not attribute every browser request to libc. [Probe source](vdso.c) and [observed kernel entries](libc-kernel-entries.csv)

Four separate VMs per platform timed 32,768 calls per path with tracing disabled. Median libc gettimeofday was 1,754.7 ns on Kykeon and 13.5 ns on Apple. Returning 32 random bytes through libc took 1,230.1 versus 74.6 ns. Applying those differences to approximately 830 time reads and 875 random reads gives about 2.5 ms per launch. This estimate uses the single-threaded probe rates and is small relative to the measured warm browser gap. [Per-VM call timings](libc-cost.csv)

A [shared-memory comparison](memfd/README.md) reproduces Chromium's named-file fallback on Apple and measures the region creation cost on both platforms.
