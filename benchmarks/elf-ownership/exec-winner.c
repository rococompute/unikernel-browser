#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

static atomic_int ready;
static char *cmd;
static char output_fd[24];
static char *mode;

static void *compete(void *arg)
{
    char *role = arg;
    atomic_fetch_add(&ready, 1);
    while (atomic_load(&ready) < 2) sched_yield();
    if (strcmp(mode, "race") && strcmp(mode, role)) {
        for (;;) sched_yield();
    }
    char *args[] = {cmd, "winner", output_fd, role, NULL};
    execv(cmd, args);
    _exit(110);
}

struct outcome { int pid, tid; char worker; };
static int run_child(int round)
{
    int fds[2];
    if (pipe(fds)) return 1;
    pid_t child = fork();
    if (child < 0) return 2;
    if (!child) {
        close(fds[0]);
        snprintf(output_fd, sizeof(output_fd), "%d", fds[1]);
        pthread_t thread;
        if (pthread_create(&thread, NULL, compete, "worker")) _exit(102);
        compete("leader");
        _exit(103);
    }
    close(fds[1]);
    int status;
    if (waitpid(child, &status, 0) != child) return 3;
    struct outcome out = {0};
    ssize_t bytes = read(fds[0], &out, sizeof(out));
    char extra;
    ssize_t more = read(fds[0], &extra, 1);
    close(fds[0]);
    if (!WIFEXITED(status) || WEXITSTATUS(status) || bytes != sizeof(out) || more != 0 ||
        out.pid != child || out.tid != child || (!strcmp(mode,"leader") && out.worker) ||
        (!strcmp(mode,"worker") && !out.worker)) {
        printf("winner check failed round=%d status=%d bytes=%zd extra=%zd child=%d pid=%d tid=%d worker=%d\n",
            round,status,bytes,more,child,out.pid,out.tid,out.worker);
        return 4;
    }
    printf("winner %d %s\n",round,out.worker ? "worker" : "leader");
    return 0;
}

int main(int argc, char **argv)
{
    cmd=argv[0];
    if (argc==4 && !strcmp(argv[1],"winner")) {
        struct outcome out={.pid=getpid(),.tid=(int)syscall(SYS_gettid),.worker=!strcmp(argv[3],"worker")};
        return write(atoi(argv[2]),&out,sizeof(out))==sizeof(out)?0:1;
    }
    if(argc!=2) return 2;
    mode=argv[1];
    for(int i=0;i<8;i++) {
        int rc=run_child(i);
        if(rc) return rc;
    }
    puts("eight unique replacement images verified");
    return 0;
}
