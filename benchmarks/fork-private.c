#define _GNU_SOURCE
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifndef FORK_PAGES
#define FORK_PAGES 4096
#endif
#ifndef DIRTY_STRIDE
#define DIRTY_STRIDE 1
#endif
enum { pages = FORK_PAGES, stride = DIRTY_STRIDE, words = 512, rounds = 8 };
_Static_assert(pages > 0 && stride > 0, "page count and stride must be positive");
static unsigned char stack[131072] __attribute__((aligned(16)));

static uint64_t now_ns(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) _exit(2);
    return t.tv_sec * 1000000000ULL + t.tv_nsec;
}

static int measure(void *unused)
{
    (void)unused;
    volatile uint64_t (*data)[words] = mmap(NULL, pages * 4096, PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (data == MAP_FAILED) return 9;

    uint64_t cost = 0, lifecycle = 0;
    for (unsigned round = 1; round <= rounds; ++round) {
        uint64_t generation = (uint64_t)round << 32;
        for (int i = 0; i < pages; i += stride) data[i][0] = generation + i;
        int gate[2], status;
        if (pipe(gate)) return 3;

        uint64_t start = now_ns();
        pid_t pid = fork();
        if (pid < 0) return 4;
        if (!pid) {
            char ready;
            if (read(gate[0], &ready, 1) != 1) _exit(5);
            for (int i = 0; i < pages; ++i) {
                if (data[i][0] != (i % stride == 0 ? generation + i : 0)) _exit(6);
                data[i][1] = i + 1;
            }
            _exit(0);
        }
        cost += now_ns() - start;

        for (int i = 0; i < pages; i += stride) data[i][0] = 0;
        if (write(gate[1], "x", 1) != 1 || waitpid(pid, &status, 0) != pid || status) return 7;
        lifecycle += now_ns() - start;
        close(gate[0]);
        close(gate[1]);
        for (int i = 0; i < pages; ++i) if (data[i][0] || data[i][1]) return 8;
    }
    dprintf(STDOUT_FILENO, "FORKS %d %d %llu\n", rounds, pages, (unsigned long long)cost);
    dprintf(STDOUT_FILENO, "LIFECYCLE %llu\n", (unsigned long long)lifecycle);
    return 0;
}

int main(void)
{
    int status;
    pid_t pid = clone(measure, stack + sizeof(stack), CLONE_NEWUSER | CLONE_NEWPID | SIGCHLD, NULL);
    if (pid < 0 || waitpid(pid, &status, 0) != pid || !WIFEXITED(status)) return 10;
    return WEXITSTATUS(status);
}
