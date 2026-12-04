#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static uint64_t timestamp(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) < 0)
        _exit(120);
    return (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

int main(int argc, char **argv)
{
    int output[2], clock_pipe[2], status;
    if (argc < 4 || pipe(output) || pipe(clock_pipe))
        return 121;
    pid_t child = fork();
    if (child < 0)
        return 122;
    if (child == 0) {
        close(clock_pipe[0]);
        close(output[0]);
        if (dup2(output[1], STDOUT_FILENO) < 0)
            _exit(123);
        close(output[1]);
        uint64_t start = timestamp();
        if (write(clock_pipe[1], &start, sizeof(start)) != sizeof(start))
            _exit(124);
        close(clock_pipe[1]);
        execv(argv[2], argv + 2);
        _exit(125);
    }
    close(output[1]);
    close(clock_pipe[1]);
    uint64_t start;
    if (read(clock_pipe[0], &start, sizeof(start)) != sizeof(start))
        return 126;
    close(clock_pipe[0]);

    /* Both fixtures fit in one pipe buffer. Detect a marker split across reads. */
    char dom[4096] = {0};
    size_t used = 0;
    uint64_t observed = 0;
    while (used < sizeof(dom) - 1) {
        ssize_t n = read(output[0], dom + used, sizeof(dom) - 1 - used);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            break;
        used += n;
        dom[used] = 0;
        if (strstr(dom, argv[1])) {
            observed = timestamp();
            break;
        }
    }
    pid_t done;
    do {
        done = waitpid(child, &status, 0);
    } while (done < 0 && errno == EINTR);
    uint64_t end = timestamp();
    close(output[0]);
    if (done != child || !WIFEXITED(status) || WEXITSTATUS(status) || !observed)
        return 127;
    printf("DOM_NS %" PRIu64 "\nSHUTDOWN_NS %" PRIu64 "\nFRAME_NS %" PRIu64 "\n",
           observed - start, end - observed, end - start);
    return 0;
}
