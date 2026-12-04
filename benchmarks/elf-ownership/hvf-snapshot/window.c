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

static void execute(const uint8_t *entry, const uint64_t args[5]) {
    for (int i = 0; i < 5; i++) check_hv(hv_vcpu_set_reg(cpu, HV_REG_X0+i, args[i]));
    check_hv(hv_vcpu_set_reg(cpu, HV_REG_PC, CODE + (entry-guest_begin)));
    check_hv(hv_vcpu_set_reg(cpu, HV_REG_CPSR, 0x3c5));
    do {
        check_hv(hv_vcpu_run(cpu));
    } while (exit_info->reason == HV_EXIT_REASON_CANCELED);
    if (exit_info->reason != HV_EXIT_REASON_EXCEPTION || exit_info->exception.syndrome >> 26 != 0x16)
        errx(1, "unexpected guest exit at IPA %#llx", exit_info->exception.physical_address);
    uint64_t result;
    check_hv(hv_vcpu_get_reg(cpu, HV_REG_X0, &result));
    if (result) errx(1, "guest comparison failed at IPA %#llx, remaining words %llu", args[0], result);
}

static void words(uint64_t addr, uint64_t count, uint64_t seed, int write) {
    execute(guest_begin, (uint64_t[]){addr, count, 8, seed, (uint64_t)write});
}

static void word(uint64_t addr, uint64_t expected, int write) {
    words(addr, 1, expected ^ 1, write);
}

static struct rusage_info_v4 usage(void) {
    struct rusage_info_v4 u;
    if (proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&u)) err(1, "proc_pid_rusage");
    return u;
}

static uint64_t first_word(size_t stage, size_t span, size_t span_bytes) {
    if (stage && span % 16 == 0) return (SEED ^ span) + stage;
    return SEED ^ span ^ (span_bytes/8);
}

static void remap_snapshot(size_t dest, size_t src, size_t size, int republish) {
    if (republish) check_hv(hv_vm_unmap(dest, size));
    mach_vm_address_t address = (mach_vm_address_t)(ram+dest);
    vm_prot_t current, maximum;
    kern_return_t rc = mach_vm_remap(mach_task_self(), &address, size, 0,
        VM_FLAGS_FIXED | VM_FLAGS_OVERWRITE, mach_task_self(), (mach_vm_address_t)(ram+src),
        TRUE, &current, &maximum, VM_INHERIT_NONE);
    if (rc != KERN_SUCCESS || address != (mach_vm_address_t)(ram+dest))
        errx(1, "mach_vm_remap failed: %s", mach_error_string(rc));
    if (republish) check_hv(hv_vm_map(ram+dest, dest, size, HV_MEMORY_READ|HV_MEMORY_WRITE|HV_MEMORY_EXEC));
}

int main(int argc, char **argv) {
    if (argc != 6) errx(1, "method window_MiB useful_MiB span_KiB children");
    int eager = !strcmp(argv[1],"guest-copy"), remap = !strcmp(argv[1],"remap");
    int stale_control = !strcmp(argv[1],"unpublished");
    if (!eager && !remap && !stale_control) return 1;
    size_t window = strtoul(argv[2],NULL,10)*MIB, useful = strtoul(argv[3],NULL,10)*MIB;
    size_t span = strtoul(argv[4],NULL,10)*1024, children = strtoul(argv[5],NULL,10);
    if (!window || window>2048*MIB || !useful || useful>window || !span || span>useful ||
        span%getpagesize() || useful%span || window%useful || children<1 || children>4) return 1;
    size_t spans = useful/span, stride = window/useful*span, ram_size = SOURCE+(children+1)*window;
    check_hv(hv_vm_create(NULL));
    ram = mmap(NULL,ram_size,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANON,-1,0);
    if (ram == MAP_FAILED) err(1,"mmap");
    memcpy(ram+CODE, guest_begin, guest_end-guest_begin);
    sys_icache_invalidate(ram+CODE, guest_end-guest_begin);
    check_hv(hv_vm_map(ram,0,ram_size,HV_MEMORY_READ|HV_MEMORY_WRITE|HV_MEMORY_EXEC));
    check_hv(hv_vcpu_create(&cpu,&exit_info,NULL));
    check_hv(hv_vcpu_set_sys_reg(cpu, HV_SYS_REG_CPACR_EL1, 3ULL << 20));
    for (size_t i=0; i<spans; i++) words(SOURCE+i*stride,span/8,SEED^i,1);
    uint64_t before = usage().ri_phys_footprint, copy_ns=0, sparse_ns=0;
    for (size_t child=0; child<children; child++) {
        size_t dest = SOURCE+(child+1)*window;
        uint64_t start = clock_ns();
        if (eager) execute(guest_copy,(uint64_t[]){SOURCE,dest,span,stride,spans});
        else remap_snapshot(dest,SOURCE,window,remap);
        uint64_t captured = clock_ns();
        copy_ns += captured-start;
        // Parent changes precede the child's first read. An incorrect alias fails here.
        for (size_t i=0; i<spans; i+=16)
            word(SOURCE+i*stride,first_word(child+1,i,span),1);
        for (size_t i=0; i<spans; i++)
            word(dest+i*stride,first_word(child,i,span),0);
        word(dest+8,child+7,1);
        word(SOURCE+8,SEED^(span/8-1),0);
        sparse_ns += clock_ns()-captured;
    }
    struct rusage_info_v4 sparse = usage();
    // Reuse the parent and validate the complete captured contents of every child.
    for (size_t i=0; i<spans; i++) words(SOURCE+i*stride,span/8,(~SEED)^i,1);
    for (size_t child=0; child<children; child++) {
        size_t dest = SOURCE+(child+1)*window;
        word(dest+8,child+7,0);
        word(dest+8,SEED^(span/8-1),1);
        for (size_t i=0; i<spans; i++) {
            word(dest+i*stride,first_word(child,i,span),0);
            words(dest+i*stride+8,span/8-1,SEED^i,0);
        }
    }
    struct rusage_info_v4 final = usage();
    printf("%s,%zu,%zu,%zu,%zu,%llu,%llu,%llu,%llu,%llu,%llu,%llu\n",argv[1],window/MIB,
        useful/MIB,span/1024,children,copy_ns,sparse_ns,before,sparse.ri_phys_footprint,
        sparse.ri_lifetime_max_phys_footprint,final.ri_phys_footprint,final.ri_lifetime_max_phys_footprint);
    check_hv(hv_vcpu_destroy(cpu));
    check_hv(hv_vm_destroy());
    if (munmap(ram,ram_size)) err(1,"munmap");
    return 0;
}
