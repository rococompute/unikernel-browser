#define _GNU_SOURCE
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static uint64_t now(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC,&t)) exit(1);
    return (uint64_t)t.tv_sec*1000000000u+t.tv_nsec;
}
int main(int argc, char **argv) {
    int rounds=argc>1?3:32768;
    int pid=getpid(), uid=getuid();
    for (int i=0;i<3;i++) {
        uint64_t begin=now();
        for (int j=0;j<rounds;j++) {
            if (i==0 && syscall(SYS_getpid)!=pid) return 2;
            if (i==1 && syscall(SYS_getuid)!=uid) return 3;
            if (i==2 && (syscall(SYS_close,-1)!=-1 || errno!=EBADF)) return 4;
        }
        printf("SYSCALL %d %llu\n",i,(unsigned long long)(now()-begin));
    }
    int fds[2];
    if (pipe(fds)) return 5;
    int child=fork();
    if (child<0) return 6;
    if (child==0) {
        close(fds[0]);
        struct timespec delay={0,10000000};
        if (nanosleep(&delay,NULL) || write(fds[1],"q",1)!=1) _exit(7);
        _exit(0);
    }
    close(fds[1]);
    char c;
    if (read(fds[0],&c,1)!=1 || c!='q') return 8;
    close(fds[0]);
    int status;
    if(waitpid(child,&status,0)!=child || !WIFEXITED(status) || WEXITSTATUS(status)) return 9;
    puts("Blocked read and child exit verified");
    return 0;
}
