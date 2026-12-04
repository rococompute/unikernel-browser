#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

static uint64_t now(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) return 0;
    return (uint64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

int main(void) {
    const char *paths[] = {
        "/sys/fs/cgroup/cpuset/chrome",
        "/sys/fs/cgroup/schedtune/chrome",
        "/etc/xdg/vulkan/implicit_layer.d"
    };
    struct stat st;
    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
        uint64_t start = now();
        for (int j = 0; j < 2000; j++) {
            long result = i < 2
                ? syscall(SYS_newfstatat, AT_FDCWD, paths[i], &st, 0)
                : syscall(SYS_openat, AT_FDCWD, paths[i],
                          O_RDONLY | O_DIRECTORY | O_NONBLOCK | O_CLOEXEC, 0);
            if (result != -1 || errno != ENOENT) return 1;
        }
        uint64_t end = now();
        if (!start || end <= start) return 2;
        printf("MISS %zu %" PRIu64 "\n", i, end - start);
    }
    return 0;
}
