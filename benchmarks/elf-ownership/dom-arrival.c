#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static uint64_t now(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) abort();
    return (uint64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

static int launch(int iteration, int reuse)
{
    char profile[80], output[16384];
    snprintf(profile, sizeof(profile), "--user-data-dir=/tmp/arrival-%d", reuse ? 0 : iteration);
    int channel[2];
    if (pipe(channel)) return 1;
    uint64_t start = now(), arrival = 0;
    pid_t child = fork();
    if (child < 0) return 2;
    if (!child) {
        close(channel[0]);
        if (dup2(channel[1], STDOUT_FILENO) < 0) _exit(126);
        close(channel[1]);
        execl("/opt/chromium/chrome", "chrome", "--headless",
              "--disable-features=WebUIOmniboxPopup,WebUIOmniboxAimPopup",
              "--disable-gpu-shader-disk-cache", profile, "--dump-dom",
              "file:///fixtures/calc.html", (char *)NULL);
        _exit(127);
    }
    close(channel[1]);
    size_t used = 0;
    while (used < sizeof(output) - 1) {
        ssize_t n = read(channel[0], output + used, sizeof(output) - 1 - used);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) return 3;
        if (!n) break;
        used += n;
        output[used] = 0;
        if (!arrival && strstr(output, "<output>42</output>")) arrival = now();
    }
    close(channel[0]);
    int status;
    pid_t done;
    do done = waitpid(child, &status, 0); while (done < 0 && errno == EINTR);
    uint64_t end = now();
    if (done != child || !WIFEXITED(status) || WEXITSTATUS(status) ||
        !arrival || used == sizeof(output) - 1) return 4;
    printf("ARRIVAL %d %" PRIu64 " %" PRIu64 "\n", iteration, arrival-start, end-arrival);
    fflush(stdout);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 2 || (strcmp(argv[1], "new") && strcmp(argv[1], "reuse"))) return 5;
    for (int i = 1; i <= 16; i++) {
        int status = launch(i, !strcmp(argv[1], "reuse"));
        if (status) return status;
    }
    return 0;
}
