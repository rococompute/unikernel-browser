#define _GNU_SOURCE
#include <inttypes.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static uint64_t now_ns(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) {
        perror("clock_gettime");
        exit(1);
    }
    return (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

static void report(const char *name, unsigned count, uint64_t start)
{
    double milliseconds = (now_ns() - start) / 1e6;
    printf("COST %s %u %.3f\n", name, count, milliseconds);
}

static void *nothing(void *arg) { return arg; }

int main(void)
{
    uint64_t start = now_ns(), value = 33;
    for (unsigned i = 0; i < 8000000; ++i)
        value = (value ^ (value >> 19)) * UINT64_C(0x100000001b3) + i;
    /* Keep the calculation inside the timed region. */
    __asm__ volatile("" : "+r"(value));
    report("compute", 8000000, start);
    printf("CHECK %" PRIu64 "\n", value);

    start = now_ns();
    for (int i = 0; i < 20000; ++i)
        if (syscall(SYS_getpid) <= 0) return 1;
    report("getpid", 20000, start);

    const size_t length = 32UL << 20;
    unsigned char *pages = mmap(NULL, length, PROT_READ | PROT_WRITE,
                                MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (pages == MAP_FAILED) return 1;
    start = now_ns();
    for (size_t offset = 0; offset < length; offset += 4096)
        pages[offset] = (unsigned char)(offset / 4096);
    report("first_touch", length / 4096, start);

    start = now_ns();
    for (int i = 1; i <= 8; ++i) {
        pid_t child = fork();
        if (child < 0) return 1;
        if (!child) _exit(pages[i * 4096] == i ? 0 : 1);
        int status;
        if (waitpid(child, &status, 0) != child || status != 0) return 1;
    }
    report("fork_with_32MiB", 8, start);
    if (munmap(pages, length)) return 1;

    start = now_ns();
    for (int i = 0; i < 64; ++i) {
        pthread_t thread;
        if (pthread_create(&thread, NULL, nothing, NULL) ||
            pthread_join(thread, NULL)) return 1;
    }
    report("threads", 64, start);
    return 0;
}
