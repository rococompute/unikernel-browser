#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <stdlib.h>

static pid_t (*libc_fork)(void);
static int chromium;
__attribute__((constructor)) static void resolve_fork(void) {
    char executable[256];
    ssize_t n = readlink("/proc/self/exe", executable, sizeof(executable));
    const char chrome[] = "/opt/chromium/chrome";
    chromium = n == sizeof(chrome)-1 && !memcmp(executable, chrome, sizeof(chrome)-1);
    libc_fork = (pid_t (*)(void))dlsym(RTLD_NEXT, "fork");
}

static uint64_t stamp(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) return 0;
    return (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

pid_t fork(void) {
    if (!libc_fork) _exit(119);
    if (!chromium) return libc_fork();
    static volatile uint64_t *scratch;
    static pid_t prepared;
    const size_t length = 16UL << 20;
    pid_t owner = getpid();
    if (prepared != owner) {
        uint64_t prepare_start = stamp();
        if (!scratch) {
            scratch = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
            if (scratch == MAP_FAILED) _exit(120);
        }
        const char *mode = getenv("FORK_LAYOUT_MODE");
        if (!mode || (strcmp(mode, "reserve") && strcmp(mode, "dirty"))) _exit(121);
        if (!strcmp(mode, "dirty"))
            for (size_t i = 0; i < length / 4096; i++) scratch[i * 512] = 1 + i + ((uint64_t)owner << 32);
        prepared = owner;
        char msg[100];
        int size = snprintf(msg, sizeof(msg), "FORK_LAYOUT %d %s %zu %llu\n", (int)owner, mode, length, (unsigned long long)(stamp() - prepare_start));
        if (size > 0 && (size_t)size < sizeof(msg)) (void)write(STDERR_FILENO, msg, size);
    }
    uint64_t start = stamp();
    pid_t child = libc_fork();
    int saved = errno;
    if (child > 0) {
        uint64_t end = stamp();
        char line[128];
        int n = snprintf(line, sizeof(line), "FORKTIME %d %d %llu %llu\n", (int)getpid(),
                         (int)child, (unsigned long long)start, (unsigned long long)end);
        if (start && end >= start && n > 0 && (size_t)n < sizeof(line))
            (void)write(STDERR_FILENO, line, (size_t)n);
    }
    errno = saved;
    return child;
}
