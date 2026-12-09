#define _GNU_SOURCE
#include <elf.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
#include <sys/random.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <unistd.h>
#include <time.h>

static int show_symbols(void) {
    uintptr_t base=getauxval(AT_SYSINFO_EHDR);
    if (!base) return 1;
    const Elf64_Ehdr *header=(const void *)base;
    const Elf64_Phdr *ph=(const void *)(base+header->e_phoff);
    const Elf64_Dyn *dyn=NULL;
    for(unsigned i=0;i<header->e_phnum;i++) if(ph[i].p_type==PT_DYNAMIC) dyn=(const void *)(base+ph[i].p_vaddr);
    if (!dyn) return 2;
    const uint32_t *hash=NULL;
    const char *strings=NULL;
    const Elf64_Sym *symbols=NULL;
    for (;dyn->d_tag!=DT_NULL;dyn++) {
        const void *p=(const void *)(base+dyn->d_un.d_ptr);
        if (dyn->d_tag==DT_HASH) hash=p;
        if (dyn->d_tag==DT_STRTAB) strings=p;
        if (dyn->d_tag==DT_SYMTAB) symbols=p;
    }
    if (!hash || !strings || !symbols || hash[1]>4096) return 3;
    for (uint32_t i=1;i<hash[1];i++)
        if (ELF64_ST_TYPE(symbols[i].st_info)==STT_FUNC && symbols[i].st_shndx!=SHN_UNDEF)
            printf("VDSO %s\n",strings+symbols[i].st_name);
    return 0;
}
static uint64_t now(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC,&t)) exit(9);
    return (uint64_t)t.tv_sec*1000000000u+t.tv_nsec;
}
int main(int argc, char **argv) {
    unsigned rounds=argc>1?32768:128;
    if (show_symbols()) return 4;
    unsigned char bytes[32];
    struct timeval tv;
    for (unsigned mode=0;mode<4;mode++) {
        printf("BEGIN %u\n",mode);fflush(stdout);
        uint64_t begin=now();
        for (unsigned iteration=0;iteration<rounds;iteration++) {
            if (mode==0 && getrandom(bytes,sizeof(bytes),0)!=sizeof(bytes)) return 5;
            if (mode==1 && syscall(SYS_getrandom,bytes,sizeof(bytes),0)!=sizeof(bytes)) return 6;
            if (mode==2 && gettimeofday(&tv,NULL)) return 7;
            if (mode==3 && syscall(SYS_gettimeofday,&tv,NULL)) return 8;
        }
        uint64_t elapsed=now()-begin;
        if (argc>1) printf("RATE %u %llu\n",mode,(unsigned long long)elapsed);
        printf("END %u\n",mode);fflush(stdout);
    }
    return 0;
}
