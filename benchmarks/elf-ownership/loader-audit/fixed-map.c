#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static uint64_t ns(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC,&t)) exit(2);
    return (uint64_t)t.tv_sec*1000000000+t.tv_nsec;
}

int main(int argc,char **argv)
{
    if(argc!=3) return 2;
    char *end;
    unsigned long stride=strtoul(argv[2],&end,10);
    if(*end || stride>256) return 2;
    int fd=open(argv[1],O_RDONLY);
    struct stat st;
    if(fd<0 || fstat(fd,&st) || st.st_size<4096) return 3;
    size_t len=(size_t)st.st_size;
    unsigned char *area=mmap(NULL,len,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(area==MAP_FAILED) return 4;
    uint64_t totals[9];
    for(unsigned round=0;round<9;round++) {
        uint64_t t=ns();
        volatile unsigned char *data=mmap(area,len,PROT_READ|PROT_EXEC,
            MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE,fd,0);
        uint64_t mapped=ns();
        if(data!=area) return 5;
        uint64_t sum=0;
        if(stride) for(size_t i=0;i<len;i+=4096*stride) sum+=data[i];
        uint64_t scanned=ns();
        if(munmap(area,len)) return 6;
        uint64_t released=ns();
        totals[round]=sum;
        printf("MAPPING %u %zu %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
               round,len,mapped-t,scanned-mapped,released-scanned,sum);
    }
    uint64_t expected=0;
    if(stride) for(size_t off=0;off<len;off+=4096*stride) {
        unsigned char c;
        if(pread(fd,&c,1,(off_t)off)!=1) return 7;
        expected+=c;
    }
    for(unsigned i=0;i<9;i++) if(totals[i]!=expected) return 8;
    if(close(fd)) return 9;
    puts("all sampled bytes matched the file");
    return 0;
}
