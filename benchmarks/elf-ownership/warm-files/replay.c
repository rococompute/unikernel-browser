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

#define PAGE 4096
static const char *chrome = "/opt/chromium/chrome";

static uint64_t now(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC,&t)) exit(2);
    return (uint64_t)t.tv_sec*1000000000+t.tv_nsec;
}

static int capture(int fd,size_t bytes) {
    size_t pages=(bytes+PAGE-1)/PAGE;
    void *mapping=mmap(NULL,bytes,PROT_NONE,MAP_PRIVATE,fd,0);
    unsigned char *vec=calloc(pages,1);
    if (mapping==MAP_FAILED || !vec || mincore(mapping,bytes,vec)) return 1;
    for(size_t i=0;i<pages;) {
        if(!(vec[i]&1)) {++i;continue;}
        size_t start=i;
        do {++i;} while(i<pages && (vec[i]&1));
        printf("%zu %zu\n",start,i-start);
    }
    free(vec);
    return munmap(mapping,bytes)!=0;
}

static int replay(int fd,size_t size) {
    FILE *manifest=fopen("/tmp/chrome-pages","r");
    if(!manifest) manifest=fopen("/chrome-pages","r");
    if(!manifest)return 1;
    uint64_t first,count,end=0;
    unsigned char buf[65536];
    size_t total=0;
    int fields;
    while((fields=fscanf(manifest,"%"SCNu64" %"SCNu64,&first,&count))==2) {
        uint64_t pages=(size+PAGE-1)/PAGE;
        if(first<end || !count || first>=pages || count>pages-first)return 1;
        end=first+count;
        size_t offset=first*PAGE,limit=end*PAGE<size?end*PAGE:size;
        while(offset<limit) {
            size_t n=limit-offset;
            if(n>sizeof(buf))n=sizeof(buf);
            ssize_t got=pread(fd,buf,n,offset);
            if(got<0 && errno==EINTR)continue;
            if(got<=0)return 1;
            offset+=(size_t)got;
            total+=(size_t)got;
        }
    }
    if(fields!=EOF || ferror(manifest) || !total || fclose(manifest))return 1;
    printf("REPLAY_BYTES %zu\n",total);
    return 0;
}

int main(int argc,char **argv) {
    if(argc!=2)return 2;
    int fd=open(chrome,O_RDONLY);
    struct stat st;
    if(fd<0 || fstat(fd,&st) || st.st_size<=0)return 1;
    if(!strcmp(argv[1],"capture"))return capture(fd,st.st_size);
    uint64_t start=now();
    if(!strcmp(argv[1],"replay")) {
        if(replay(fd,st.st_size))return 1;
    } else if(strcmp(argv[1],"none"))return 2;
    if(close(fd))return 1;
    printf("PREP_NS %"PRIu64"\n",now()-start);
    fflush(stdout);
    execl("/usr/bin/repeated-launch","repeated-launch","dom-no-shader-cache","4",(char *)NULL);
    execl("/tmp/repeated-launch","repeated-launch","dom-no-shader-cache","4",(char *)NULL);
    return 1;
}
