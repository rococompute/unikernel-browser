#define _GNU_SOURCE
#include <fcntl.h>
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

static int evict_file(const char *path, const struct stat *st, int type, struct FTW *walk)
{
    (void)walk;
    if (type != FTW_F || !S_ISREG(st->st_mode) || st->st_size == 0)
        return 0;
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        perror(path);
        return 1;
    }
    int error = posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);
    close(fd);
    if (error) fprintf(stderr, "%s: %s\n", path, strerror(error));
    return error != 0;
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    int cold = strcmp(argv[1], "evicted") == 0;
    if (!cold && strcmp(argv[1], "resident") != 0) return 2;
    sync();
    if (cold) {
        const char *roots[] = {"/opt/chromium", "/usr/lib", "/usr/share", "/fixtures"};
        for (size_t i = 0; i < sizeof(roots) / sizeof(*roots); ++i)
            if (nftw(roots[i], evict_file, 16, FTW_PHYS) != 0) return 1;
    }
    int fd = open("/opt/chromium/chrome", O_RDONLY);
    long page_size = sysconf(_SC_PAGESIZE);
    struct stat st;
    if (fd < 0 || fstat(fd, &st) || st.st_size <= 0 || page_size <= 0) return 1;
    size_t pages = (st.st_size + page_size - 1) / page_size;
    unsigned char *vec = malloc(pages);
    void *mapping = mmap(NULL, st.st_size, PROT_NONE, MAP_PRIVATE, fd, 0);
    if (!vec || mapping == MAP_FAILED || mincore(mapping, st.st_size, vec)) {
        perror("executable residency");
        return 1;
    }
    size_t resident = 0;
    for (size_t i = 0; i < pages; ++i) resident += vec[i] & 1;
    printf("Chromium executable resident pages: %zu/%zu\n", resident, pages);
    return resident != (cold ? 0 : pages);
}
