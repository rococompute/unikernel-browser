#define _GNU_SOURCE
#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

enum { active = 32, rounds = 4, guard = 65536, page = 4096 };

static uint64_t now(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) abort();
    return (uint64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

static void checkpoint(int observe, int phase)
{
    if (!observe) return;
    printf("REST %d\n", phase);
    fflush(stdout);
    struct timespec delay = {.tv_nsec = 250000000};
    while (nanosleep(&delay, &delay) < 0)
        if (errno != EINTR) abort();
    printf("RESUME %d\n", phase);
    fflush(stdout);
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "0") == 0 && strcmp(argv[2], "observe") == 0) {
        for (int i = 0; i <= 4; ++i) checkpoint(1, i);
        puts("STACK 0 0 0 0 0 0");
        return 0;
    }
    int observe = argc == 3 && strcmp(argv[2], "observe") == 0;
    size_t stack = (argc == 2 || observe) ? strtoul(argv[1], NULL, 10) : 0;
    if ((stack != 524288 && stack != 2097152 && stack != 8388608) ||
        sysconf(_SC_PAGESIZE) != page) return 1;
    size_t length = stack + guard;
    unsigned char *maps[active];
    uint64_t reserve = 0, protect = 0, touch = 0, unmap = 0;
    int batches = observe ? 1 : rounds;
    checkpoint(observe, 0);
    for (int r = 0; r < batches; ++r) {
        for (int i = 0; i < active; ++i) {
            uint64_t start = now();
            maps[i] = mmap(NULL, length, PROT_NONE,
                           MAP_PRIVATE | MAP_ANONYMOUS | MAP_STACK, -1, 0);
            if (maps[i] == MAP_FAILED) return 2;
            reserve += now() - start;
        }
        checkpoint(observe, 1);
        for (int i = 0; i < active; ++i) {
            uint64_t start = now();
            if (mprotect(maps[i] + guard, stack, PROT_READ | PROT_WRITE)) return 3;
            protect += now() - start;
        }
        checkpoint(observe, 2);
        for (int i = 0; i < active; ++i) {
            uint64_t start = now();
            for (int j = 1; j <= 4; ++j) {
                volatile unsigned char *at = maps[i] + length - j * page;
                if (*at != 0) return 4;
                *at = (unsigned char)(1 + i + j);
            }
            touch += now() - start;
        }
        checkpoint(observe, 3);
        for (int i = 0; i < active; ++i) {
            for (int j = 1; j <= 4; ++j)
                if (maps[i][length - j * page] != 1 + i + j) return 5;
            uint64_t start = now();
            if (munmap(maps[i], length)) return 6;
            unmap += now() - start;
        }
    }
    checkpoint(observe, 4);
    printf("STACK %zu %d %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
           stack, active * batches, reserve, protect, touch, unmap);
    return 0;
}
