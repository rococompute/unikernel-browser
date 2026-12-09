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
    char control[64];
    for (int stage = 0; stage < 7; ++stage) {
        if (stage == 5 && write(fd[0], "x", 1) != 1) return 2;
        if (stage == 6) { close(fd[0]); fd[0] = -1; }
        struct sockaddr_un from = {0};
        struct msghdr msg = {.msg_iov = vectors, .msg_iovlen = stage == 1 ? 2 : stage == 2 ? 0 : 1,
                             .msg_control = control, .msg_controllen = sizeof(control),
                             .msg_flags = 37, .msg_name = stage == 4 ? &from : NULL,
                             .msg_namelen = stage == 4 ? sizeof(from) : 0};
        vectors[0].iov_len = stage == 3 ? 0 : 1;
        data[0] = 0;
        errno = 0;
        ssize_t rc = recvmsg(fd[1], &msg, MSG_DONTWAIT);
        int code = rc < 0 ? errno : 0;
        printf("STATE %d %zd %d %zu %d %u %d\n", stage, rc, code, (size_t)msg.msg_controllen,
               msg.msg_flags, (unsigned)msg.msg_namelen, (int)data[0]);
        if ((stage == 0 || stage == 1 || stage == 4) && (rc != -1 || code != EAGAIN)) return 3;
        if (stage == 5 && (rc != 1 || data[0] != 'x')) return 4;
        if (stage == 6 && rc != 0) return 5;
    }
    unlink(path);
    close(listen_fd);
    close(fd[0]);
    close(fd[1]);
    return 0;
}
