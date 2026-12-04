#define _XOPEN_SOURCE 700
#include <ftw.h>
#include <limits.h>
#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/wait.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

static unsigned files;
static uint64_t logical;
static int cleanup;
static int inspect_entry(const char *path, const struct stat *st, int type, struct FTW *visit)
{
    (void)visit;
    if (type == FTW_F && S_ISREG(st->st_mode)) {
        files++;
        logical += st->st_size;
    }
    return cleanup ? remove(path) : 0;
}

static int stamp(uint64_t *result)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) < 0) return -1;
    *result = (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
    return 0;
}

static int measure(const char *mode, int iteration)
{
    char output_path[64], profile[64];
    snprintf(output_path, sizeof(output_path), "/tmp/browser-output-%d", iteration);
    cleanup = strcmp(mode, "delete") == 0;
    char directory[40];
    snprintf(directory, sizeof(directory), "/tmp/profile-%d", strcmp(mode, "reuse") ? iteration : 0);
    snprintf(profile, sizeof(profile), "--user-data-dir=%s", directory);
    char *dom[] = {"/opt/chromium/chrome", "--headless",
        "--disable-features=WebUIOmniboxPopup,WebUIOmniboxAimPopup",
        profile, "--dump-dom", "file:///fixtures/calc.html",
        "--disable-gpu-shader-disk-cache", NULL};
    int output = open(output_path, O_RDWR|O_CREAT|O_EXCL, 0600);
    if (output < 0) return 127;
    int fd[2];
    if (pipe(fd) < 0) return 121;
    pid_t pid = fork();
    if (pid < 0) return 122;
    if (pid == 0) {
        close(fd[0]);
        if (dup2(output, 1) < 0) _exit(128);
        close(output);

        uint64_t start;
        if (stamp(&start) < 0 || write(fd[1], &start, sizeof(start)) != sizeof(start)) _exit(123);
        close(fd[1]);
        execv(dom[0], dom);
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
    char text[16384];
    ssize_t n=pread(output,text,sizeof(text)-1,0);
    if (n<1 || n==sizeof(text)-1) return 130;
    close(output);
    text[n]=0;
    if (!strstr(text,"<output>42</output>")) return 131;
    files = 0;
    logical = 0;
    uint64_t walk_start, walk_end;
    if (stamp(&walk_start) || nftw(directory, inspect_entry, 16, FTW_DEPTH | FTW_PHYS)
        || unlink(output_path) || stamp(&walk_end)) return 133;
    printf("PROFILE %d %u %" PRIu64 " %" PRIu64 "\n", iteration, files, logical, walk_end - walk_start);
    printf("RUN %d %" PRIu64 "\n", iteration, end-start);
    fflush(stdout);
    return 0;
}

static void checkpoint(int n) {
    printf("REST %d\n", n); fflush(stdout);
    struct timespec delay = {.tv_nsec=250000000};
    while(nanosleep(&delay,&delay)<0 && errno==EINTR) {}
    printf("RESUME %d\n", n); fflush(stdout);
}
int main(int argc, char **argv)
{
    if (argc != 2 && argc != 3) return 120;
    if (strcmp(argv[1],"reuse") && strcmp(argv[1],"delete") && strcmp(argv[1],"retain")) return 120;
    long launches = 64;
    if (argc == 3) {
        char *end;
        launches = strtol(argv[2], &end, 10);
        if (*end || launches < 1 || launches >= INT_MAX) return 120;
    }
    checkpoint(0);
    for (int i = 1; i <= launches; ++i) {
        int status = measure(argv[1], i);
        if (status) return status;
        if ((i & (i-1)) == 0 || i==48) checkpoint(i);
    }
    return 0;
}
