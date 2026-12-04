#define _GNU_SOURCE
#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <string.h>
#include <sys/socket.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

struct workload {
    const char *scope;
    int socketpairs;
};

static int measure(const struct workload *work, int count) {
    const int calls = 1024;
    int fds[64], peers[64], ep = epoll_create1(EPOLL_CLOEXEC);
    if (ep < 0) return 1;
    for (int i = 0; i < count; ++i) {
        if (work->socketpairs) {
            int pair[2];
            if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0, pair)) return 2;
            fds[i] = pair[0];
            peers[i] = pair[1];
        } else {
            fds[i] = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
            peers[i] = fds[i];
        }
        struct epoll_event interest = {.events = EPOLLIN, .data.u64 = (uint64_t)i};
        if (fds[i] < 0 || epoll_ctl(ep, EPOLL_CTL_ADD, fds[i], &interest)) return 2;
    }

    for (int ready = 0; ready <= 1; ++ready) {
        uint64_t one = 1;
        if (ready && write(peers[count - 1], &one, sizeof one) != sizeof one) return 3;
        struct timespec start, end;
        if (clock_gettime(CLOCK_MONOTONIC, &start)) return 4;
        for (int i = 0; i < calls; ++i) {
            struct epoll_event result;
            int n = epoll_wait(ep, &result, 1, 0);
            if (n != ready || (ready && (result.events != EPOLLIN ||
                                         result.data.u64 != (uint64_t)(count - 1)))) return 5;
        }
        if (clock_gettime(CLOCK_MONOTONIC, &end)) return 6;
        long long ns = (end.tv_sec - start.tv_sec) * INT64_C(1000000000) + end.tv_nsec - start.tv_nsec;
        printf("EPOLL %s %d %d %d %lld\n", work->scope, count, ready, calls, ns);
    }
    for (int i = 0; i < count; ++i) {
        if (close(fds[i])) return 7;
        if (work->socketpairs && close(peers[i])) return 7;
    }
    return close(ep) != 0;
}

static int series(void *arg) {
    const struct workload *work = arg;
    const int widths[] = {1, 8, 32, 64};
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
        int status = measure(work, widths[i]);
        if (status) {
            fprintf(stderr, "width %d failed at %d (errno %d)\n", widths[i], status, errno);
            return status;
        }
    }
    return fflush(stdout) != 0;
}

int main(int argc, char **argv) {
    static _Alignas(16) char stack[65536];
    int status;
    int pairs = argc == 2 && strcmp(argv[1], "socketpair") == 0;
    if (argc != 1 && !pairs) return 10;
    struct workload initial = {"initial", pairs}, nested = {"nested", pairs};
    if (series(&initial)) return 8;
    int pid = clone(series, stack + sizeof stack, CLONE_NEWUSER | CLONE_NEWPID | SIGCHLD, &nested);
    if (pid < 0 || waitpid(pid, &status, 0) != pid) return 9;
    return !WIFEXITED(status) || WEXITSTATUS(status) != 0;
}
