#define _GNU_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

static uint64_t now(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) _exit(2);
    return (uint64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

static int region(int named, int generation)
{
    char path[80];
    int fd;
    if (named) {
        snprintf(path, sizeof(path), "/dev/shm/browser-probe-%d-%d", getpid(), generation);
        fd = open(path, O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
        if (fd < 0 || unlink(path)) return 1;
    } else {
        fd = syscall(SYS_memfd_create, "browser-probe", 1);
        if (fd < 0) return 1;
    }
    if (ftruncate(fd, 4096)) return 1;
    volatile unsigned char *p = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED || *p != 0) return 1;
    *p = 42;
    volatile unsigned char *alias = mmap(NULL, 4096, PROT_READ, MAP_SHARED, fd, 0);
    if (alias == MAP_FAILED || *alias != 42 || munmap((void *)alias, 4096)) return 1;
    return munmap((void *)p, 4096) || close(fd);
}

int main(void)
{
    for (int round = 0; round < 4; round++)
        for (int i = 0; i < 2; i++) {
            int named = (i + round) % 2;
            uint64_t start = now();
            for (int j = 0; j < 128; j++)
                if (region(named, round * 128 + j)) { perror("region"); return 1; }
            printf("REGION %d %d %llu\n", round, named, (unsigned long long)(now() - start));
        }
    return 0;
}
