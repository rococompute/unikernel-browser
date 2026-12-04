#include "solo5.h"
#include "hvt_cpu_aarch64.h"

#define PAGES 8192u
#define BLOCKS (PAGES / 512)
#define PA_MASK 0x0000fffffffff000ULL
#define CONTIGUOUS (1ULL << 52)
#define ALIGNED __attribute__((aligned(4096)))
static uint64_t root[512] ALIGNED, directory[512] ALIGNED, middle[512] ALIGNED;
static uint64_t leaves[BLOCKS][512] ALIGNED;

static void switch_root(uint64_t ttbr)
{
    __asm__ volatile("dsb ishst\n msr ttbr0_el1,%0\n isb\n"
                     "tlbi vmalle1\n dsb ish\n isb" :: "r"(ttbr) : "memory");
}

/* Keep the boot mapping of the first 2 MiB, including its protected pages.
 * The probe uses a dedicated 128 MiB VM and the tender's boot attributes. */
static int prepare(uintptr_t start, unsigned mode, int execute)
{
    if (start & (2097152 - 1)) return 1;
    unsigned block = start >> 21;
    if (!block || block + BLOCKS > 64) return 1;
    root[0] = (uintptr_t)directory | PGT_DESC_TYPE_TABLE;
    directory[0] = (uintptr_t)middle | PGT_DESC_TYPE_TABLE;
    directory[4] = AARCH64_MMIO_BASE | PROT_SECT_DEVICE_nGnRE;
    middle[0] = AARCH64_PTE_PGT_BASE | PGT_DESC_TYPE_TABLE;
    for (unsigned b = 1; b < 64; ++b)
        middle[b] = ((uintptr_t)b << 21) | PROT_SECT_NORMAL_EXEC;
    for (unsigned b = 0; b < BLOCKS; ++b) {
        uint64_t pa = start + ((uintptr_t)b << 21);
        uint64_t entry = pa | (execute ? PROT_SECT_NORMAL_EXEC : PROT_SECT_NORMAL) | SECT_RDONLY;
        middle[block+b] = entry;
        if (mode == 2) continue;
        uint64_t attributes = (entry & ~(PA_MASK | CONTIGUOUS | 3ULL)) | 3;
        if (mode == 1) attributes |= CONTIGUOUS;
        for (unsigned j = 0; j < 512; ++j)
            leaves[b][j] = (pa + ((uintptr_t)j << 12)) | attributes;
        middle[block+b] = (uintptr_t)leaves[b] | 3;
    }
    return 0;
}

static void number(uint64_t n)
{
    char digits[21]; unsigned i = sizeof(digits);
    do { digits[--i] = '0' + n % 10; n /= 10; } while (n);
    solo5_console_write(digits+i, sizeof(digits)-i);
}

static uintptr_t offset(unsigned page)
{
    return ((uintptr_t)page << 12) + ((page * 73u) & 4095);
}

static uint64_t measure(volatile uint8_t *data, unsigned stride, unsigned rounds)
{
    uint64_t sum = 0;
    for (unsigned r = 0; r < rounds; ++r) {
        unsigned page = 0;
        for (unsigned i = 0; i < PAGES; ++i) {
            sum += data[offset(page)];
            page = (page + stride) & (PAGES - 1);
        }
    }
    return sum;
}

/* Link the functions into the executable segment so the runner can preserve
 * its ordinary stage-two execute permissions. Each page uses the same offset
 * as the data test rounded down to a cache line. */
extern const unsigned char translation_functions[];
__asm__(".pushsection .text.translation_probe,\"ax\",%progbits\n"
        ".balign 4096\n.global translation_functions\ntranslation_functions:\n"
        ".set probe_page,0\n.rept 8704\n.set probe_offset,((probe_page*73)&4032)\n"
        ".space probe_offset\nadd w0,w0,#1\nret\n.space 4088-probe_offset\n"
        ".set probe_page,probe_page+1\n.endr\n.popsection");
static uint64_t call_pages(uintptr_t start, unsigned stride, unsigned rounds)
{
    unsigned sum = 0;
    for (unsigned r = 0; r < rounds; ++r) {
        unsigned page = 0;
        for (unsigned i = 0; i < PAGES; ++i) {
            unsigned linked_page = ((start - (uintptr_t)translation_functions) >> 12) + page;
            uintptr_t addr = (uintptr_t)translation_functions + (offset(linked_page) & ~(uintptr_t)63);
            sum = ((unsigned (*)(unsigned))addr)(sum);
            page = (page + stride) & (PAGES - 1);
        }
    }
    return sum;
}

int solo5_app_main(const struct solo5_start_info *si)
{
    const struct hvt_boot_info *boot = (const void *)HVT_AARCH64_BOOT_INFO;
    if (boot->mem_size != 128UL * 1024 * 1024) return 1;
    uintptr_t start = (si->heap_start + 2097151) & ~(uintptr_t)2097151;
    if (start + PAGES * 4096UL > si->heap_start + si->heap_size) return 1;
    uint64_t original;
    __asm__ volatile("mrs %0,ttbr0_el1" : "=r"(original));
    if (!si->cmdline[0] || si->cmdline[0] < '0' || si->cmdline[0] > '5') return 2;
    unsigned order = si->cmdline[0] - '0';
    volatile uint8_t *data = (void *)start;
    int execute = si->cmdline[1] == 'i';
    if (execute) start = ((uintptr_t)translation_functions + 2097151) & ~(uintptr_t)2097151;
    else for (unsigned i=0; i<PAGES; ++i) data[offset(i)] = i % 256;
    uint64_t expected = execute ? PAGES : PAGES / 256 * (255 * 256 / 2);
    for (unsigned m=0; m<3; ++m) {
        unsigned mode = (order + (order < 3 ? m : 2-m)) % 3;
        if (prepare(start,mode,execute)) return 3;
        switch_root((uintptr_t)root);
        for (unsigned walk=0; walk<2; ++walk) {
            unsigned stride = walk ? 2053 : 1;
            uint64_t warm = execute ? call_pages(start,stride,2) : measure(data,stride,2);
            if (warm != 2 * expected) return 4;
            uint64_t begin = solo5_clock_monotonic();
            uint64_t sum = execute ? call_pages(start,stride,128) : measure(data,stride,128);
            uint64_t elapsed = solo5_clock_monotonic() - begin;
            if (sum != expected * 128) return 5;
            solo5_console_write("TRANSLATE ",10); number(mode); solo5_console_write(" ",1);
            number(stride); solo5_console_write(" ",1); number(elapsed); solo5_console_write("\n",1);
        }
        switch_root(original);
    }
    return 0;
}
