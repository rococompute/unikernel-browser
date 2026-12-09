#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

extern void *__wrap_memcpy(void *, const void *, size_t);
int main(void) {
    size_t page = (size_t)sysconf(_SC_PAGESIZE);
    unsigned char *src = mmap(NULL, 3*page, PROT_NONE, MAP_PRIVATE|MAP_ANON, -1, 0);
    unsigned char *dst = mmap(NULL, 3*page, PROT_NONE, MAP_PRIVATE|MAP_ANON, -1, 0);
    if (src == MAP_FAILED || dst == MAP_FAILED ||
        mprotect(src+page, page, PROT_READ|PROT_WRITE) || mprotect(dst+page, page, PROT_READ|PROT_WRITE)) return 1;
    src += page; dst += page;
    for (size_t i=0; i<page; i++) src[i]=(unsigned char)(i*79u+i/17u);
    if (mprotect(src,page,PROT_READ)) return 2;
    size_t cases=0;
    for (size_t n=0; n<=page; n++) {
        if (n>384 && n<page-128 && (n%509)>1) continue;
        size_t slack=page-n;
        size_t offsets[]={0,slack,slack/3,slack/5,slack/7,slack/11};
        for (size_t i=0;i<6;i++) for (size_t j=0;j<6;j++) {
            size_t a=offsets[i], b=offsets[j];
            memset(dst,0xc3,page);
            if (__wrap_memcpy(dst+b,src+a,n)!=dst+b || memcmp(dst+b,src+a,n)) return 3;
            for (size_t k=0;k<b;k++) if (dst[k]!=0xc3) return 4;
            for (size_t k=b+n;k<page;k++) if (dst[k]!=0xc3) return 5;
            cases++;
        }
    }
    printf("%zu guarded copies verified\n",cases);
    return 0;
}
