#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void *control_copy(void *, const void *, size_t);
void *__wrap_memcpy(void *, const void *, size_t);

static uint64_t now(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) exit(2);
    return (uint64_t)t.tv_sec*1000000000u+t.tv_nsec;
}
int main(void) {
    const size_t window = 32u << 20;
    unsigned char *src, *dst;
    if (posix_memalign((void **)&src,4096,window+4096) ||
        posix_memalign((void **)&dst,4096,window+4096)) return 3;
    for (size_t i=0;i<window+4096;i++) src[i]=(unsigned char)(i*79+i/31);
    memset(dst,0,window+4096);
    const size_t sizes[] = {4096, 131072, 1048576, 16777216};
    for (unsigned trial=0;trial<4;trial++) {
        for (unsigned index=0;index<4;index++) {
            size_t n=sizes[index];
            for (unsigned rotating=0;rotating<2;rotating++) {
                for (unsigned slot=0;slot<2;slot++) {
                    unsigned variant=(trial+index+rotating+slot)%2;
                    void *(*copy)(void *,const void *,size_t)=variant?__wrap_memcpy:control_copy;
                    uint64_t begin=now();
                    for (size_t pos=0;pos<window*2;pos+=n) {
                        size_t off=rotating ? pos%window : 0;
                        copy(dst+off,src+off+512,n);
                    }
                    uint64_t elapsed=now()-begin;
                    if (memcmp(dst,src+512,rotating?window:n)) return 4;
                    printf("COPY %u %zu %u %u %llu\n",trial,n,rotating,variant,(unsigned long long)elapsed);
                }
            }
        }
    }
    free(src);free(dst);return 0;
}
