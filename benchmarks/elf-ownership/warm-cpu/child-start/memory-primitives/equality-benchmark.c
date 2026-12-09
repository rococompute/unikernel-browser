#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
int baseline(const uint64_t *,const uint64_t *);
int candidate(const uint64_t *,const uint64_t *);
static uint64_t now(void) {
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t)) exit(2);
    return (uint64_t)t.tv_sec*1000000000u+t.tv_nsec;
}
int main(void) {
    const size_t pages=1024, bytes=pages*4096;
    unsigned char *a,*b;
    if(posix_memalign((void **)&a,4096,bytes) || posix_memalign((void **)&b,4096,bytes+512)) return 1;
    for(size_t i=0;i<bytes;i++) a[i]=(unsigned char)(i*73+i/37);
    for(unsigned shape=0;shape<4;shape++) {
        memcpy(b+512,a,bytes);
        for(size_t page=0;page<pages;page++) {
            unsigned char *start=b+512+4096*page;
            if(shape==1 || (shape==3 && page%4==0)) start[0]^=1;
            if(shape==2) start[4095]^=1;
        }
        for(unsigned trial=0;trial<4;trial++) for(unsigned slot=0;slot<2;slot++) {
            unsigned v=(trial+shape+slot)%2;
            int (*fn)(const uint64_t *,const uint64_t *)=v?candidate:baseline;
            unsigned count=0;
            uint64_t start=now();
            for(unsigned loop=0;loop<16;loop++) for(size_t page=0;page<pages;page++) {
                size_t off=4096*page;
                count+=fn((const uint64_t *)(a+off),(const uint64_t *)(b+512+off));
            }
            uint64_t elapsed=now()-start;
            unsigned expected=shape==0?16*pages:shape==3?12*pages:0;
            if(count!=expected) return 3;
            printf("EQUAL %u %u %u %llu\n",trial,shape,v,(unsigned long long)elapsed);
        }
    }
    free(a);free(b);return 0;
}
