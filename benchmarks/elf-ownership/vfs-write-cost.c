#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static uint64_t now(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) abort();
    return (uint64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

enum { trials = 1000, capacity = 16384 };
static unsigned char model[capacity], actual[capacity], payload[1024];

static int check(int fd, size_t expected)
{
    struct stat st;
    return !fstat(fd, &st) && st.st_size == (off_t)expected &&
        pread(fd, actual, sizeof(actual), 0) == (ssize_t)expected &&
        !memcmp(model, actual, expected);
}

int main(void)
{
    int fd = open("/tmp/write-cost", O_CREAT | O_EXCL | O_RDWR, 0600);
    if (fd < 0) return 1;
    uint64_t times[4] = {0};
    for (unsigned i = 0; i < trials; i++) {
        memset(payload, 1 + i % 251, sizeof(payload));
        memset(model, 0, sizeof(model));
        if (ftruncate(fd, 0)) return 2;
        uint64_t t = now();
        for (unsigned j = 0; j < 8; j++)
            if (pwrite(fd, payload, sizeof(payload), j * sizeof(payload)) != sizeof(payload)) return 3;
        times[0] += now()-t;
        memset(model, payload[0], 8192);
        if (!check(fd, 8192)) return 4;
        memset(payload, 255 - i % 251, sizeof(payload));
        t = now();
        for (unsigned j=0; j<8; j++)
            if (pwrite(fd, payload, 17, 130*j+1) != 17) return 5;
        times[1] += now()-t;
        for (unsigned j=0; j<8; j++) memset(model+130*j+1, payload[0], 17);
        if (!check(fd, 8192)) return 12;
        if (ftruncate(fd, 73)) return 6;
        t = now();
        if (pwrite(fd, payload, sizeof(payload), 8193) != sizeof(payload)) return 7;
        times[2] += now()-t;
        memset(model+73, 0, 8193-73);
        memcpy(model+8193, payload, sizeof(payload));
        if (!check(fd, 8193 + sizeof(payload))) return 8;
        t = now();
        if (ftruncate(fd, capacity)) return 9;
        times[3] += now()-t;
        if (!check(fd, capacity)) return 10;
    }
    if (close(fd) || unlink("/tmp/write-cost")) return 11;
    printf("WRITES %u %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
           trials, times[0], times[1], times[2], times[3]);
    return 0;
}
