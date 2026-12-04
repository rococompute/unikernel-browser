#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

static int resident(int fd, size_t length, size_t page_size, size_t *count)
{
    void *ptr = mmap(NULL, length, PROT_NONE, MAP_PRIVATE, fd, 0);
    if (ptr == MAP_FAILED) return -1;
    size_t pages = (length + page_size - 1) / page_size;
    unsigned char *vec = calloc(pages, 1);
    int rc = vec ? mincore(ptr, length, vec) : -1;
    *count = 0;
    if (rc == 0)
        for (size_t i = 0; i < pages; ++i) *count += vec[i] & 1;
    free(vec);
    if (munmap(ptr, length)) return -1;
    return rc;
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    const long page = sysconf(_SC_PAGESIZE);
    if (page < 1) return 1;
    char group[32], path[4096];
    while (scanf("%31s %4095s", group, path) == 2) {
        int fd = open(path, O_RDONLY);
        struct stat st;
        size_t before, after;
        if (fd < 0 || fstat(fd, &st) || st.st_size <= 0 ||
            resident(fd, st.st_size, page, &before)) return 1;
        if (!strcmp(group, argv[1]) || !strcmp("all", argv[1])) {
            int error = posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);
            if (error) { fprintf(stderr, "%s: %s\n", path, strerror(error)); return 1; }
        }
        if (resident(fd, st.st_size, page, &after) || close(fd)) return 1;
        printf("CACHE %s %s %zu %zu %zu\n", group, path,
               ((size_t)st.st_size + page-1)/page, before, after);
    }
    return ferror(stdin) || ferror(stdout);
}
