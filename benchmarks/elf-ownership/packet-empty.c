#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static uint64_t clock_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) return 0;
    return (uint64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

static int measure(int type) {
    int fd[2];
    if (socketpair(AF_UNIX, type, 0, fd)) return 1;
    char data[112], result[112], ancillary[64];
    memset(data, 95, sizeof(data));
    struct iovec iov = {result, sizeof(result)};
    uint64_t start = clock_ns();
    for (int i = 0; i < 8192; ++i) {
        struct msghdr msg = {.msg_iov = &iov, .msg_iovlen = 1,
                             .msg_control = ancillary, .msg_controllen = sizeof(ancillary)};
        data[0] = (char)i;
        if (send(fd[0], data, sizeof(data), 0) != sizeof(data) ||
            recvmsg(fd[1], &msg, 0) != sizeof(result) || msg.msg_flags ||
            msg.msg_controllen || memcmp(data, result, sizeof(data))) return 2;
    }
    uint64_t end = clock_ns();
    if (!start || end <= start) return 3;
    printf("PACKET %d %llu\n", type, (unsigned long long)(end-start));
    close(fd[0]);
    close(fd[1]);
    return 0;
}

int main(void) {
    return measure(SOCK_STREAM) || measure(SOCK_SEQPACKET);
}
