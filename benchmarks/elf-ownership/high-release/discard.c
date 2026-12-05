#define _GNU_SOURCE
#include <stdio.h>
#include <sys/mman.h>

int main(void)
{
    const size_t page = 4096, size = 1UL << 30;
    volatile unsigned char *p = mmap(NULL, size, PROT_READ | PROT_WRITE,
                                    MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (p == MAP_FAILED) return 1;
    for (size_t i = 0; i < 16; ++i) p[i * page] = i + 1;
    p[size - page] = 99;
    if (madvise((void *)(p + 4 * page), 2 * page, MADV_DONTNEED)) return 2;
    for (size_t i = 0; i < 16; ++i)
        if (p[i * page] != (i == 4 || i == 5 ? 0 : i + 1)) return 3;
    if (madvise((void *)(p + 8 * page), size / 2, MADV_DONTNEED)) return 4;
    for (size_t i = 8; i < 16; ++i) if (p[i * page]) return 5;
    if (p[7 * page] != 8 || p[size - page] != 99) return 6;
    if (munmap((void *)p, size)) return 7;
    puts("DISCARD PASS");
    return 0;
}
