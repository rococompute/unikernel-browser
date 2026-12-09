#define _GNU_SOURCE
#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static uint64_t nanos(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) return 0;
    return (uint64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

int main(void) {
    int fd[2];
    char data[2];
    struct iovec vectors[] = {{data, 1}, {data + 1, 1}};
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, fd)) return 1;
    for (size_t count = 1; count <= 2; ++count) {
        struct msghdr msg = {.msg_iov = vectors, .msg_iovlen = count};
        uint64_t start = nanos();
        for (int j = 0; j < 16384; ++j) {
            if (recvmsg(fd[1], &msg, MSG_DONTWAIT) != -1 || errno != EAGAIN) return 2;
        }
        printf("EMPTY %zu %" PRIu64 "\n", count, nanos() - start);
    }
    close(fd[0]);
    close(fd[1]);
    return 0;
}
