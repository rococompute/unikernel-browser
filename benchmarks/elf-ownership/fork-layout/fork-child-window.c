#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <string.h>
#include <unistd.h>

static pid_t (*libc_fork)(void);
static int chromium;
static uint64_t stamp(void);
static __thread uint64_t prepare_time, parent_time;
static void before_fork(void) { prepare_time = stamp(); }
static void after_fork(void) { parent_time = stamp(); }
/* Keep the child callback independent of stdio locks inherited at fork. */
static char *decimal(char *out, uint64_t number)
{
    char digits[20];
    unsigned n = 0;
    do { digits[n++] = '0' + number % 10; number /= 10; } while (number);
    while (n) *out++ = digits[--n];
    return out;
}
static void child_fork(void)
{
    uint64_t reached = stamp();
    int saved = errno;
    char line[80] = "CHILDWINDOW ";
    char *end = decimal(line + sizeof("CHILDWINDOW ") - 1, prepare_time);
    *end++ = ' ';
    end = decimal(end, reached);
    *end++ = '\n';
    (void)write(STDERR_FILENO, line, (size_t)(end-line));
    errno = saved;
}


__attribute__((constructor)) static void resolve_fork(void) {
    char executable[256];
    ssize_t n = readlink("/proc/self/exe", executable, sizeof(executable));
    const char chrome[] = "/opt/chromium/chrome";
    chromium = n == sizeof(chrome)-1 && !memcmp(executable, chrome, sizeof(chrome)-1);
    if (chromium && pthread_atfork(before_fork, after_fork, child_fork)) _exit(120);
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
    prepare_time = parent_time = 0;
    uint64_t start = stamp();
    pid_t child = libc_fork();
    int saved = errno;
    if (child > 0) {
        uint64_t end = stamp();
        char line[192];
        int n = snprintf(line, sizeof(line), "FORKWINDOW %d %d %llu %llu %llu %llu\n", (int)getpid(),
                         (int)child, (unsigned long long)start, (unsigned long long)prepare_time,
                         (unsigned long long)parent_time, (unsigned long long)end);
        if (start && end >= start && n > 0 && (size_t)n < sizeof(line))
            (void)write(STDERR_FILENO, line, (size_t)n);
    }
    errno = saved;
    return child;
}
