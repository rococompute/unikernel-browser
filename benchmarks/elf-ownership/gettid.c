#define _GNU_SOURCE
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int measure(const char *label, long expected) {
    const int iterations = 65536;
    struct timespec start, end;
    if (clock_gettime(CLOCK_MONOTONIC, &start)) return 1;
    for (int i = 0; i < iterations; i++) {
        if (syscall(SYS_gettid) != expected) return 2;
    }
    if (clock_gettime(CLOCK_MONOTONIC, &end)) return 3;
    long long elapsed = (end.tv_sec - start.tv_sec) * INT64_C(1000000000)
                      + end.tv_nsec - start.tv_nsec;
    printf("TID %s %d %lld\n", label, iterations, elapsed);
    return fflush(stdout) != 0;
}

static int child(void *unused) {
    (void)unused;
    return measure("namespace", 1);
}

int main(void) {
    static _Alignas(16) char stack[65536];
    int status;
    if (measure("initial", getpid())) return 4;
    int pid = clone(child, stack + sizeof stack, CLONE_NEWUSER | CLONE_NEWPID | SIGCHLD, NULL);
    if (pid < 0 || waitpid(pid, &status, 0) != pid) return 5;
    return !WIFEXITED(status) || WEXITSTATUS(status) != 0;
}
