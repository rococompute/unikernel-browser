// arm64 macOS HVF probe. Run with the com.apple.security.hypervisor entitlement.
#include <Hypervisor/Hypervisor.h>
#include <libkern/OSCacheControl.h>
#include <libproc.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <sys/mman.h>
#include <err.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define MIB (1024UL * 1024)
#define CODE 0x10000UL
#define SOURCE (2*MIB)
#define SEED UINT64_C(0xab470d8107620000)
extern const uint8_t guest_begin[], guest_copy[], guest_end[];
static hv_vcpu_t cpu;
static hv_vcpu_exit_t *exit_info;
static uint8_t *ram;

static void check_hv(hv_return_t status) {
    if (status != HV_SUCCESS) errx(1, "HVF error %#x", status);
}

static uint64_t clock_ns(void) {
    return clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW);
}

#define EXTENT (64 * MIB)
static size_t host_page, write_faults;
static uint8_t *history, *saved;
static int armed;

static int capture_write(void) {
    uint64_t syndrome=exit_info->exception.syndrome;
    uint64_t ipa=exit_info->exception.physical_address;
    if (!armed || exit_info->reason != HV_EXIT_REASON_EXCEPTION ||
        (syndrome>>26)!=0x24 || !(syndrome & (1U<<6)) ||
        (syndrome & 0x3c)!=0x0c || ipa<SOURCE || ipa>=SOURCE+EXTENT) return 0;
    size_t offset=(ipa-SOURCE) & ~(host_page-1);
    if (saved[offset/host_page]) errx(1,"duplicate write fault");
    memcpy(history+offset,ram+SOURCE+offset,host_page);
    saved[offset/host_page]=1;
    ++write_faults;
    check_hv(hv_vm_protect(SOURCE+offset,host_page,HV_MEMORY_READ|HV_MEMORY_WRITE));
    return 1;
}
static void execute(const uint8_t *entry, const uint64_t args[5]) {
    for (int i = 0; i < 5; i++) check_hv(hv_vcpu_set_reg(cpu, HV_REG_X0+i, args[i]));
    check_hv(hv_vcpu_set_reg(cpu, HV_REG_PC, CODE + (entry-guest_begin)));
    check_hv(hv_vcpu_set_reg(cpu, HV_REG_CPSR, 0x3c5));
    do {
        check_hv(hv_vcpu_run(cpu));
    } while (exit_info->reason == HV_EXIT_REASON_CANCELED || capture_write());
    if (exit_info->reason != HV_EXIT_REASON_EXCEPTION || exit_info->exception.syndrome >> 26 != 0x16)
        errx(1, "unexpected guest exit at IPA %#llx, syndrome %#llx", exit_info->exception.physical_address, exit_info->exception.syndrome);
    uint64_t result;
    check_hv(hv_vcpu_get_reg(cpu, HV_REG_X0, &result));
    if (result) errx(1, "guest comparison failed at IPA %#llx, remaining words %llu", args[0], result);
}

static void words(uint64_t addr, uint64_t count, uint64_t seed, int write) {
    execute(guest_begin, (uint64_t[]){addr, count, 8, seed, (uint64_t)write});
}

static struct rusage_info_v4 usage(void) {
    struct rusage_info_v4 u;
    if (proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&u)) err(1, "proc_pid_rusage");
    return u;
}

int main(int argc,char **argv) {
    if (argc!=3) errx(1,"method: eager or trap, write interval in host pages");
    int trap=!strcmp(argv[1],"trap");
    if (!trap && strcmp(argv[1],"eager")) return 2;
    host_page=getpagesize();
    size_t step=strtoul(argv[2],NULL,10),pages=EXTENT/host_page;
    if (!step || step>pages || pages%step) return 2;
    size_t ram_size=SOURCE+2*EXTENT;
    check_hv(hv_vm_create(NULL));
    ram = mmap(NULL,ram_size,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANON,-1,0);
    if (ram == MAP_FAILED) err(1,"mmap");
    memcpy(ram+CODE, guest_begin, guest_end-guest_begin);
    sys_icache_invalidate(ram+CODE, guest_end-guest_begin);
    check_hv(hv_vm_map(ram,0,ram_size,HV_MEMORY_READ|HV_MEMORY_WRITE|HV_MEMORY_EXEC));
    check_hv(hv_vcpu_create(&cpu,&exit_info,NULL));
    check_hv(hv_vcpu_set_sys_reg(cpu, HV_SYS_REG_CPACR_EL1, 3ULL << 20));
    history=ram+SOURCE+EXTENT;
    saved=calloc(pages,1);
    if (!saved) err(1,"calloc");
    words(SOURCE,EXTENT/8,SEED,1);
    uint64_t start=clock_ns();
    if (trap) {
        check_hv(hv_vm_protect(SOURCE,EXTENT,HV_MEMORY_READ));
        armed=1;
    } else {
        execute(guest_copy,(uint64_t[]){SOURCE,SOURCE+EXTENT,EXTENT,EXTENT,1});
    }
    uint64_t capture=clock_ns()-start;
    start=clock_ns();
    execute(guest_begin,(uint64_t[]){SOURCE,pages/step,host_page*step,~SEED,1});
    uint64_t writes=clock_ns()-start;
    if (write_faults != (trap?pages/step:0)) errx(1,"wrong fault count");
    uint64_t peak=usage().ri_lifetime_max_phys_footprint;
    for (size_t i=0; i<EXTENT/8; ++i) {
        const uint64_t *view=(const void*)((!trap || saved[i*8/host_page])?history:ram+SOURCE);
        uint64_t original=SEED^(EXTENT/8-i);
        if(view[i]!=original) errx(1,"snapshot mismatch at %zu",i);
        uint64_t expected=(i%(host_page*step/8)==0)?(~SEED^(pages/step-i/(host_page*step/8))):original;
        if(((uint64_t*)(ram+SOURCE))[i]!=expected) errx(1,"parent mismatch at %zu",i);
    }
    printf("%s,%zu,%zu,%zu,%llu,%llu,%llu\n",argv[1],host_page,step,write_faults,capture,writes,peak);
    free(saved);
    check_hv(hv_vcpu_destroy(cpu));
    check_hv(hv_vm_destroy());
    if (munmap(ram,ram_size)) err(1,"munmap");
    return 0;
}
