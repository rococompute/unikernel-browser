#define _GNU_SOURCE
#include <errno.h>
#include <sys/un.h>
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
    const char *path = "/tmp/recv-benchmark.sock";
    struct sockaddr_un address = {.sun_family = AF_UNIX, .sun_path = "/tmp/recv-benchmark.sock"};
    int listen_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    fd[0] = socket(AF_UNIX, SOCK_STREAM, 0);
    if (listen_fd < 0 || fd[0] < 0 ||
        bind(listen_fd, (struct sockaddr *)&address, sizeof(address)) ||
        listen(listen_fd, 1) || connect(fd[0], (struct sockaddr *)&address, sizeof(address)))
        return 1;
    fd[1] = accept4(listen_fd, NULL, NULL, SOCK_NONBLOCK);
    if (fd[1] < 0) return 1;
    for (size_t count = 1; count <= 2; ++count) {
        struct msghdr msg = {.msg_iov = vectors, .msg_iovlen = count};
        uint64_t start = nanos();
        for (int j = 0; j < 16384; ++j) {
            if (recvmsg(fd[1], &msg, MSG_DONTWAIT) != -1 || errno != EAGAIN) return 2;
        }
        printf("EMPTY %zu %" PRIu64 "\n", count, nanos() - start);
    }
    unlink(path);
    close(listen_fd);
    close(fd[0]);
    close(fd[1]);
    return 0;
}
