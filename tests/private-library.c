#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(test) do { \
    if (!(test)) { \
        dprintf(2, "private library check failed at line %d (%s), errno %d\n", __LINE__, #test, errno); \
        return 1; \
    } \
} while (0)

int main(void) {
    int fd = open("/library.so", O_RDONLY);
    struct stat st;
    CHECK(fd >= 0 && fstat(fd, &st) == 0);
    size_t size = st.st_size, rounded = (size + 4095) & ~(size_t)4095;
    unsigned char *arena = mmap(NULL, rounded + 16384, PROT_NONE,
                                MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(arena != MAP_FAILED);
    unsigned char *base = (void *)(((uintptr_t)arena + 16383) & ~(uintptr_t)16383);
    CHECK(mmap(base, size, PROT_READ | PROT_EXEC, MAP_PRIVATE | MAP_FIXED | MAP_DENYWRITE, fd, 0) == base);
    unsigned char buf[4096];
    for (size_t off = 0; off < size; off += sizeof buf) {
        size_t n = size - off < sizeof buf ? size - off : sizeof buf;
        CHECK(pread(fd, buf, n, off) == (ssize_t)n && memcmp(buf, base + off, n) == 0);
    }
    int pipefd[2];
    CHECK(pipe(pipefd) == 0 && write(pipefd[1], base + 32768, 64) == 64);
    CHECK(read(pipefd[0], buf, 64) == 64 && memcmp(buf, base + 32768, 64) == 0);
    volatile unsigned char *page = base + 32768;
    unsigned char initial = *page;
    CHECK(mprotect((void *)page, 4096, PROT_READ | PROT_WRITE) == 0);
    *page = initial ^ 0x5a;
    int pid = fork(), status;
    CHECK(pid >= 0);
    if (!pid) {
        CHECK(*page == (initial ^ 0x5a));
        *page = initial ^ 0x33;
        CHECK(*page == (initial ^ 0x33));
        _exit(0);
    }
    CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK(*page == (initial ^ 0x5a));
    CHECK(pread(fd, buf, 1, 32768) == 1 && buf[0] == initial);
    CHECK(munmap((void *)page, 4096) == 0);
    CHECK(mmap((void *)page, 4096, PROT_READ, MAP_PRIVATE | MAP_FIXED, fd, 32768) == page && *page == initial);
    /* Clear whole host pages and both partial edges of a private file map. */
    size_t clear_offset = 65536 + 4096;
    size_t clear_size = 1048576 + 8192;
    CHECK(clear_offset + clear_size + 4096 < size);
    unsigned char *clear = base + clear_offset;
    CHECK(mmap(clear, clear_size, PROT_READ | PROT_WRITE,
               MAP_PRIVATE | MAP_FIXED | MAP_ANONYMOUS, -1, 0) == clear);
    for (size_t i = 0; i < clear_size; ++i)
        CHECK(clear[i] == 0);
    CHECK(pread(fd, buf, sizeof buf, clear_offset - sizeof buf) == (ssize_t)sizeof buf);
    CHECK(memcmp(clear - sizeof buf, buf, sizeof buf) == 0);
    CHECK(pread(fd, buf, sizeof buf, clear_offset + clear_size) == (ssize_t)sizeof buf);
    CHECK(memcmp(clear + clear_size, buf, sizeof buf) == 0);
    CHECK(munmap(arena, rounded + 16384) == 0);
    CHECK(close(pipefd[0]) == 0 && close(pipefd[1]) == 0 && close(fd) == 0);
    puts("private ELF read, pipe, write, fork and replacement passed");
    return 0;
}
