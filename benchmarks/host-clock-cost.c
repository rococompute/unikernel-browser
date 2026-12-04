#define _GNU_SOURCE
#include <stdio.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

static unsigned long ticks(void) {
    unsigned long value;
    __asm__ volatile("isb; mrs %0, cntvct_el0" : "=r"(value) :: "memory");
    return value;
}

int main(void) {
    const int rounds = 32768;
    unsigned long hz;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(hz));
    for (int i = 0; i < 3; ++i) {
        struct timespec t;
        struct timeval v;
        unsigned long start = ticks();
        for (int j = 0; j < rounds; ++j) {
            long rc = i == 2 ? syscall(SYS_gettimeofday, &v, NULL) :
                syscall(SYS_clock_gettime, i ? CLOCK_REALTIME : CLOCK_MONOTONIC, &t);
            if (rc) return 1;
        }
        printf("CLOCK %d %.2f\n", i, (ticks()-start)*1e9/hz/rounds);
    }
    return 0;
}
