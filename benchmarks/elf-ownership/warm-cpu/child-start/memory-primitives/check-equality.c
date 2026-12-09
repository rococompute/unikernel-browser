#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
int candidate(const uint64_t *, const uint64_t *);

int main(void) {
    const size_t page = (size_t)sysconf(_SC_PAGESIZE);
    uint8_t *a = mmap(NULL, 3*page, PROT_NONE, MAP_PRIVATE|MAP_ANON, -1, 0);
    uint8_t *b = mmap(NULL, 3*page, PROT_NONE, MAP_PRIVATE|MAP_ANON, -1, 0);
    if (a==MAP_FAILED || b==MAP_FAILED || mprotect(a+page,page,PROT_READ|PROT_WRITE) ||
        mprotect(b+page,page,PROT_READ|PROT_WRITE)) return 1;
    a+=page; b+=page;
    size_t tests=0;
    size_t offsets[]={0,8,512,page-4096};
    for (size_t i=0;i<4;i++) for (size_t j=0;j<4;j++) {
        size_t x=offsets[i], y=offsets[j];
        if (x+4096>page || y+4096>page) continue;
        for (size_t k=0;k<4096;k++) a[x+k]=(uint8_t)(k*179+k/53+i+j);
        memcpy(b+y,a+x,4096);
        if (!candidate((uint64_t *)(a+x),(uint64_t *)(b+y))) return 2;
        for (size_t k=0;k<4096;k++) {
            b[y+k]^=(uint8_t)(1u<<(k%8));
            if (candidate((uint64_t *)(a+x),(uint64_t *)(b+y))) return 3;
            b[y+k]=a[x+k];
            tests++;
        }
    }
    printf("%zu altered pages verified\n",tests);
    return 0;
}
