#define _GNU_SOURCE
#include <errno.h>
#include <inttypes.h>
#include <linux/futex.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

enum { rounds = 4096 };
static atomic_int turn;
_Static_assert(sizeof(turn) == 4, "Linux futex word must occupy four bytes");

static uint64_t now(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) abort();
    return (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

static long futex(int op, int value) {
    return syscall(SYS_futex, &turn, op | FUTEX_PRIVATE_FLAG, value, NULL, NULL, 0);
}

struct counts {
    int slept, raced, woken;
};

static void exchange(int mine, struct counts *counts) {
    for (int i = 0; i < rounds; i++) {
        while (atomic_load_explicit(&turn, memory_order_acquire) != mine) {
            long rc = futex(FUTEX_WAIT, 1 - mine);
            if (rc == 0) counts->slept++;
            else if (errno == EAGAIN) counts->raced++;
            else if (errno != EINTR) abort();
        }
        atomic_store_explicit(&turn, 1 - mine, memory_order_release);
        long n = futex(FUTEX_WAKE, 1);
        if (n < 0 || n > 1) abort();
        counts->woken += (int)n;
    }
}

static void *peer(void *counts) {
    exchange(1, counts);
    return NULL;
}

int main(void) {
    uint64_t start = now();
    for (int i = 0; i < rounds; i++)
        if (futex(FUTEX_WAKE, 1) != 0) return 1;
    printf("EMPTY %d %" PRIu64 "\n", rounds, now() - start);

    struct counts a = {0}, b = {0};
    pthread_t thread;
    start = now();
    if (pthread_create(&thread, NULL, peer, &b)) return 2;
    exchange(0, &a);
    if (pthread_join(thread, NULL) || atomic_load(&turn) != 0) return 3;
    printf("HANDOFF %d %" PRIu64 " %d %d %d\n", 2 * rounds, now() - start,
           a.slept + b.slept, a.raced + b.raced, a.woken + b.woken);
    return 0;
}
