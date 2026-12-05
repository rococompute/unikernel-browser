#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int wait_eof(int fd)
{
    char c;
    ssize_t n;
    do n = read(fd, &c, 1); while (n < 0 && errno == EINTR);
    close(fd);
    return n == 0;
}

static int worker(const char *mode, int ready)
{
    int count = !strcmp(mode, "empty") ? 0 : 128;
    for (int i = 0; i < count; i++) {
        int done[2];
        if (pipe(done)) return 10;
        pid_t child = fork();
        if (child < 0) return 11;
        if (!child) _exit(0);
        close(done[1]);
        if (!wait_eof(done[0])) return 12;
        if (!strcmp(mode, "reaped")) {
            int status;
            pid_t result;
            do result = waitpid(child, &status, 0); while (result < 0 && errno == EINTR);
            if (result != child || status != 0) return 13;
        }
    }
    if (write(ready, "R", 1) != 1) return 14;
    close(ready);
    for (;;) pause();
}

int main(int argc, char **argv)
{
    if (argc != 4) return 1;
    if (!strcmp(argv[1], "worker")) return worker(argv[2], atoi(argv[3]));
    const char *mode = argv[1];
    if (strcmp(mode, "empty") && strcmp(mode, "reaped") && strcmp(mode, "retained")) return 2;
    int ready[2];
    if (pipe(ready)) return 3;
    pid_t child = fork();
    if (child < 0) return 4;
    if (!child) {
        char descriptor[24];
        snprintf(descriptor, sizeof(descriptor), "%d", ready[1]);
        close(ready[0]);
        execl(argv[0], argv[0], "worker", mode, descriptor, NULL);
        _exit(5);
    }
    close(ready[1]);
    char token;
    if (read(ready[0], &token, 1) != 1 || token != 'R') return 6;
    close(ready[0]);
    printf("PRELUDE %s complete\n", mode);
    fflush(stdout);
    execl(argv[2], argv[2], "dom-no-shader-cache", argv[3], NULL);
    return 7;
}
