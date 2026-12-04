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

static int remove_entry(const char *path, const struct stat *st, int type, struct FTW *visit)
{
    (void)st;
    (void)type;
    (void)visit;
    return remove(path);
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
    int reap_children = !strcmp(mode, "dom-reap-children");
    int no_shader_cache = reap_children || !strcmp(mode, "dom-no-shader-cache");
    int cleanup = !strcmp(mode, "dom-cleanup");
    char directory[] = "/tmp/profile-XXXXXX";
    if (cleanup) {
        if (!mkdtemp(directory)) return 132;
        snprintf(profile, sizeof(profile), "--user-data-dir=%s", directory);
    } else {
        snprintf(profile, sizeof(profile), "--user-data-dir=/tmp/profile-%d", iteration);
    }
    char *dom[] = {"/opt/chromium/chrome", "--headless",
        "--disable-features=WebUIOmniboxPopup,WebUIOmniboxAimPopup",
        profile, "--dump-dom", "file:///fixtures/calc.html",
        no_shader_cache ? "--disable-gpu-shader-disk-cache" : NULL, NULL};
    char *version[] = {"/opt/chromium/chrome", "--version", NULL};
    int render = cleanup || no_shader_cache || !strcmp(mode, "dom");
    int list = strcmp(mode, "libraries") == 0;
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
        if (list && setenv("LD_TRACE_LOADED_OBJECTS", "1", 1) < 0) _exit(129);
        uint64_t start;
        if (stamp(&start) < 0 || write(fd[1], &start, sizeof(start)) != sizeof(start)) _exit(123);
        close(fd[1]);
        execv(version[0], render ? dom : version);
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
    if (reap_children) {
        unsigned int count = 0;
        for (;;) {
            pid_t child = waitpid(-1, &status, WNOHANG);
            if (child > 0) {
                ++count;
                continue;
            }
            if (child < 0 && errno == EINTR) continue;
            if (child < 0 && errno != ECHILD) return 134;
            break;
        }
        if (stamp(&end) < 0 || end < start) return 125;
        printf("REAPED %d %u\n", iteration, count);
    }
    char text[16384];
    ssize_t n=pread(output,text,sizeof(text)-1,0);
    if (n<1 || n==sizeof(text)-1) return 130;
    close(output);
    text[n]=0;
    if (!strstr(text,list ? "libglib-2.0.so.0 =>" : render ? "<output>42</output>" : "Chromium 156.0.8078.79") || strstr(text,"not found")) return 131;

    if (cleanup && (nftw(directory, remove_entry, 16, FTW_DEPTH | FTW_PHYS) || unlink(output_path))) {
        perror("clean guest profile");
        return 133;
    }
    printf("RUN %d %" PRIu64 "\n", iteration, end-start);
    fflush(stdout);
    return 0;
}

static void pause_ms(long ms) {
    struct timespec delay={.tv_sec=ms/1000,.tv_nsec=(ms%1000)*1000000};
    while(nanosleep(&delay,&delay)<0 && errno==EINTR) {}
}
static void mark(const char *edge,const char *kind,int n) {
    extern long syscall(long,...);
    syscall(0x7e31, !strcmp(edge,"begin") ? 1L : 2L, !strcmp(kind,"browser") ? 3L : !strcmp(kind,"loop") ? 2L : 1L, (long)n);
    uint64_t time;
    if(stamp(&time))exit(111);
    printf("COST %s %s %d %"PRIu64"\n",edge,kind,n,time);fflush(stdout);
}
int main(void) {
    pause_ms(600);
    for (int i=1;i<=8;i++) {
        mark("begin","idle",i);
        pause_ms(150);
        mark("end","idle",i);
        mark("begin","loop",i);
        uint64_t count=100000000, sum=0;
        __asm__ volatile("1: add %0,%0,#1\n subs %1,%1,#1\n b.ne 1b":"+r"(sum),"+r"(count)::"cc");
        if(sum!=100000000)return 112;
        mark("end","loop",i);
        mark("begin","browser",i);
        if(measure("dom-no-shader-cache",i))return 113;
        mark("end","browser",i);
    }
    pause_ms(180);
    return 0;
}
