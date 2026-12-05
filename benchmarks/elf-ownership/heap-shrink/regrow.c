#include <stdint.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <unistd.h>

int main(void)
{
    const uintptr_t page = 4096;
    uintptr_t original = syscall(SYS_brk, 0);
    uintptr_t first = (original + page - 1) & ~(page - 1);
    uintptr_t end = first + 513 * page;
    uintptr_t cut = first + 103;
    if ((uintptr_t)syscall(SYS_brk, end) != end) return 1;
    volatile unsigned char *data = (volatile unsigned char *)first;
    for (size_t n = 0; n < 513; ++n) data[n * page] = 73;
    if ((uintptr_t)syscall(SYS_brk, cut) != cut ||
        (uintptr_t)syscall(SYS_brk, end) != end) return 2;
    int prefix = data[0];
    size_t nonzero = 0;
    for (size_t n = 1; n < 513; ++n) nonzero += data[n * page] != 0;
    if ((uintptr_t)syscall(SYS_brk, original) != original) return 3;
    printf("REGROW prefix=%d nonzero=%zu/512\n", prefix, nonzero);
    return prefix != 73 || nonzero != 0;
}
