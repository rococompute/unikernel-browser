#define _GNU_SOURCE
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

enum { pages = 2113, children = 4 };
static unsigned char stack[131072] __attribute__((aligned(16)));
static uint64_t expected(unsigned page, unsigned generation)
{
    unsigned slot = page % children;
    return ((uint64_t)(slot < generation ? slot + 1 : 0) << 32) + page + 1;
}
static int checked_wait(pid_t child)
{
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && !WEXITSTATUS(status);
}
static int run(void *unused)
{
    (void)unused;
    volatile uint64_t *p = mmap(NULL, pages * 4096, PROT_READ | PROT_WRITE,
                                MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return 1;
    for (unsigned repeat = 0; repeat < 5; ++repeat) {
        for (unsigned i = 0; i < pages; ++i) p[i*512] = expected(i, 0);
        pid_t child[children];
        int gate[children][2];
        for (unsigned n = 0; n < children; ++n) {
            if (pipe(gate[n])) return 2;
            child[n] = fork();
            if (child[n] < 0) return 3;
            if (!child[n]) {
                char ready;
                close(gate[n][1]);
                if (read(gate[n][0], &ready, 1) != 1 || ready != 42) _exit(4);
                for (unsigned i = 0; i < pages; ++i) {
                    if (p[i*512] != expected(i,n)) _exit(5);
                    p[i*512] = 0;
                }
                _exit(0);
            }
            close(gate[n][0]);
            for (unsigned i=n; i<pages; i+=children) p[i*512] = expected(i,n+1);
        }
        for (unsigned j = 0; j < children; ++j) {
            unsigned n = (repeat + 3*j) % children;
            char ready = 42;
            if (write(gate[n][1], &ready, 1) != 1 || close(gate[n][1]) || !checked_wait(child[n])) return 6;
            for (unsigned i=0; i<pages; ++i) if (p[i*512] != expected(i,children)) return 7;
        }
    }
    return munmap((void *)p, pages*4096) != 0;
}
int main(void)
{
    pid_t child = clone(run, stack + sizeof(stack), CLONE_NEWUSER | CLONE_NEWPID | SIGCHLD, NULL);
    if (!checked_wait(child)) return 8;
    puts("VERIFIED 20 sibling snapshots");
    return 0;
}
