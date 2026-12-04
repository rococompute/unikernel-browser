#define _GNU_SOURCE
#include <sched.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

enum { pages = 512 };
static volatile uint64_t probe_pages[pages][512] __attribute__((aligned(4096)));
static char stack[131072] __attribute__((aligned(16)));
static int trial(void *arg) {
    int stride = *(int *)arg;
    for (int i=0;i<pages;i++) probe_pages[i][0] = (uint64_t)i + 987654321;
    if (syscall(500, probe_pages, sizeof(probe_pages))) return 8;
    pid_t child = fork();
    if (child < 0) return 2;
    if (!child) {
        if (stride == 513) {
            int fd[2];
            if (pipe(fd)) _exit(10);
            for(int i=0;i<pages;i+=16) {
                uint64_t value;
                if(write(fd[1],(const void*)probe_pages[i],8)!=8) _exit(11);
                if(read(fd[0],&value,8)!=8 || value!=(uint64_t)i+987654321) _exit(13);
            }
            close(fd[0]);close(fd[1]);
        } else if (stride) for (int i=0;i<pages;i+=abs(stride)) {
            if (stride>0) {
                if (probe_pages[i][0] != (uint64_t)i+987654321) _exit(3);
            } else probe_pages[i][0] = 401;
        }
        _exit(0);
    }
    int status;
    if (waitpid(child,&status,0)!=child || !WIFEXITED(status)) return 4;
    if (WEXITSTATUS(status)) return WEXITSTATUS(status);
    for (int i=0;i<pages;i++) if (probe_pages[i][0] != (uint64_t)i+987654321) return 5;
    return 0;
}
int main(int argc,char **argv) {
    if (argc!=2) return 6;
    int stride=atoi(argv[1]),status;
    pid_t pid=clone(trial,stack+sizeof(stack),CLONE_NEWUSER|CLONE_NEWPID|SIGCHLD,&stride);
    if (pid<0 || waitpid(pid,&status,0)!=pid || !WIFEXITED(status)) return 7;
    return WEXITSTATUS(status);
}
