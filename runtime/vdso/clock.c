#include "counter.h"

#define CLOCK_MONOTONIC 1
#define CLOCK_MONOTONIC_COARSE 6
#define SYS_CLOCK_GETTIME 113

struct timespec { long seconds, nanoseconds; };
extern const volatile unsigned long browser_clock_deadline __attribute__((visibility("hidden")));

long __kernel_clock_gettime(long id, struct timespec *out)
{
    if (id == CLOCK_MONOTONIC || id == CLOCK_MONOTONIC_COARSE) {
        unsigned long ticks = browser_ticks();
        if (ticks < browser_clock_deadline) {
            unsigned long ns = browser_nanoseconds(ticks, browser_frequency());
            out->seconds = ns / 1000000000UL;
            out->nanoseconds = ns % 1000000000UL;
            return 0;
        }
    }
    register long result __asm__("x0") = id;
    register struct timespec *destination __asm__("x1") = out;
    register long syscall_number __asm__("x8") = SYS_CLOCK_GETTIME;
    __asm__ volatile("svc 0" : "+r"(result) : "r"(destination), "r"(syscall_number) : "memory");
    return result;
}
