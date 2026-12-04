#define _POSIX_C_SOURCE 200809L
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
static uint64_t ns(struct timespec t) {return (uint64_t)t.tv_sec*1000000000+t.tv_nsec;}
static int run(const char *file,unsigned round) {
    int marker[2],start[2];
    if(pipe(marker)||pipe(start))return 1;
    pid_t pid=fork();
    if(pid<0)return 1;
    if(pid==0) {
        close(marker[0]);close(start[0]);
        if(dup2(marker[1],1)<0)_exit(125);
        close(marker[1]);
        struct timespec t;
        if(clock_gettime(CLOCK_MONOTONIC,&t)||write(start[1],&t,sizeof(t))!=sizeof(t))_exit(126);
        close(start[1]);execl(file,file,(char *)NULL);_exit(127);
    }
    close(marker[1]);close(start[1]);
    int status;struct timespec a,b,c;
    if(waitpid(pid,&status,0)!=pid || clock_gettime(CLOCK_MONOTONIC,&c) ||
       !WIFEXITED(status) || WEXITSTATUS(status) ||
       read(start[0],&a,sizeof(a))!=sizeof(a) || read(marker[0],&b,sizeof(b))!=sizeof(b) ||
       ns(b)<ns(a) || ns(c)<ns(b))return 1;
    close(marker[0]);close(start[0]);
    printf("FIXUPS %s %u %"PRIu64" %"PRIu64"\n",file,round,ns(b)-ns(a),ns(c)-ns(a));fflush(stdout);
    return 0;
}
int main(int argc,char **argv) {
    if(argc!=2)return 2;
    for(unsigned r=0;r<8;++r) {
        const char *a=(r+atoi(argv[1]))%2?"./rela":"./relr";
        const char *b=a[5]=='a'?"./relr":"./rela";
        if(run(a,r)||run(b,r))return 1;
    }
    return 0;
}
