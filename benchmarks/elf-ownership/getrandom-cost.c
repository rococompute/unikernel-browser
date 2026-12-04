#define _GNU_SOURCE
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/random.h>
#include <time.h>

static uint64_t now(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) return 0;
    return (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

int main(void) {
    const size_t sizes[] = {1, 8, 16, 32, 48, 256, 4096};
    unsigned char buf[4096];
    for (size_t i = 0; i < sizeof(sizes)/sizeof(*sizes); ++i) {
        const size_t size = sizes[i];
        const int count = 8192;
        uint64_t start = now();
        for (int j = 0; j < count; ++j)
            if (getrandom(buf, size, 0) != (ssize_t)size) return 1;
        uint64_t end = now();
        if (!start || end < start) return 2;
        printf("RANDOM %zu %d %" PRIu64 "\n", size, count, end - start);
    }
    return 0;
}
