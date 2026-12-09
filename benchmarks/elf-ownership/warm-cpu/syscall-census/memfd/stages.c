#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

static uint64_t ticks(void)
{
    uint64_t t;
    __asm__ volatile("isb; mrs %0, cntvct_el0" : "=r"(t) :: "memory");
    return t;
}

enum { CREATE, SIZE, MAP, WRITE, ALIAS, READ, UNMAP_ALIAS, UNMAP, CLOSE, STAGES };
static int sample(size_t length, size_t stride, uint64_t totals[STAGES])
{
    uint64_t stamp[STAGES + 1];
    stamp[0] = ticks();
    int fd = syscall(SYS_memfd_create, "region", 1);
    stamp[1] = ticks();
    if (fd < 0 || ftruncate(fd, length)) return 1;
    stamp[2] = ticks();
    volatile unsigned char *p = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    stamp[3] = ticks();
    if (p == MAP_FAILED) return 1;
    for (size_t i = 0; i < length; i += stride) {
        if (p[i] != 0) return 1;
        p[i] = 42;
    }
    stamp[4] = ticks();
    volatile unsigned char *alias = mmap(NULL, length, PROT_READ, MAP_SHARED, fd, 0);
    stamp[5] = ticks();
    if (alias == MAP_FAILED) return 1;
    for (size_t i = 0; i < length; i += stride)
        if (alias[i] != 42) return 1;
    stamp[6] = ticks();
    if (munmap((void *)alias, length)) return 1;
    stamp[7] = ticks();
    if (munmap((void *)p, length)) return 1;
    stamp[8] = ticks();
    if (close(fd)) return 1;
    stamp[9] = ticks();
    for (int i = 0; i < STAGES; i++) totals[i] += stamp[i+1] - stamp[i];
    return 0;
}

int main(void)
{
    const size_t lengths[] = {4096, 65536, 1048576};
    unsigned long hz;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(hz));
    for (unsigned round = 0; round < 3; round++)
        for (unsigned j = 0; j < 3; j++) {
            size_t length = lengths[(j + round) % 3];
            for (int i = 0; i < 2; i++) {
                int dense = (i + round + j) % 2;
                uint64_t total[STAGES] = {0};
                for (int k = 0; k < 8; k++)
                    if (sample(length, dense ? 4096 : length, total)) return 1;
                printf("STAGES %u %zu %d %lu", round, length, dense, hz);
                for (int k = 0; k < STAGES; k++) printf(" %llu", (unsigned long long)total[k]);
                puts("");
            }
        }
    return 0;
}
