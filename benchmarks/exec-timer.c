#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int stamp(uint64_t *result)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) < 0) return -1;
    *result = (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) return 120;
    int fd[2];
    if (pipe(fd) < 0) return 121;
    pid_t pid = fork();
    if (pid < 0) return 122;
    if (pid == 0) {
        close(fd[0]);
        uint64_t start;
        if (stamp(&start) < 0 || write(fd[1], &start, sizeof(start)) != sizeof(start)) _exit(123);
        close(fd[1]);
        execv(argv[1], argv + 1);
        _exit(124);
    }
    close(fd[1]);
    int status;
    pid_t done;
    do done = waitpid(pid, &status, 0); while (done < 0 && errno == EINTR);
    uint64_t start, end;
    if (done != pid || stamp(&end) < 0 || read(fd[0], &start, sizeof(start)) != sizeof(start) || end < start)
        return 125;
    close(fd[0]);
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) return 126;
    printf("FRAME_NS %" PRIu64 "\n", end-start);
    return 0;
}
