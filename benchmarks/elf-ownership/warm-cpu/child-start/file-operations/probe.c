#define _GNU_SOURCE
#include <fcntl.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

static uint64_t now(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) return 0;
    return (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

static int measure(int file, char const *name, unsigned char const *expected) {
    unsigned char data[4096];
    uint64_t start = now();
    for (unsigned i = 0; i < 4096; i++) {
        if (pread(file, data, sizeof(data), 0) != sizeof(data) || memcmp(data, expected, 8)) return 2;
    }
    printf("VFS %s pread %" PRIu64 "\n", name, now() - start);
    start = now();
    for (unsigned i = 0; i < 4096; i++) {
        void *p = mmap(NULL, 4096, PROT_READ, MAP_PRIVATE, file, 0);
        if (p == MAP_FAILED || memcmp(p, expected, 8) || munmap(p, 4096)) return 3;
    }
    printf("VFS %s mmap %" PRIu64 "\n", name, now() - start);
    return 0;
}

int main(int argc, char **argv) {
    static unsigned char page[4096];
    int disk = open(argv[0], O_RDONLY), mem = open("/tmp/vfs-live", O_RDWR|O_CREAT|O_TRUNC, 0600);
    if (disk < 0 || mem < 0 || pread(disk, page, sizeof(page), 0) != sizeof(page) || memcmp(page, "\177ELF", 4)) return 1;
    if (measure(disk, "binary", page)) return 4;
    memcpy(page, "livefile", 8);
    if (write(mem, page, sizeof(page)) != sizeof(page) || measure(mem, "written", page)) return 5;
    memcpy(page, "updated!", 8);
    if (ftruncate(mem, 0) || pwrite(mem, page, sizeof(page), 0) != sizeof(page) || measure(mem, "rewritten", page)) return 6;
    close(mem);close(disk);
    return 0;
}
