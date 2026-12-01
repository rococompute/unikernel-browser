#include "counter.h"
#include "browser_vdso_bytes.h"

/* The gap between the low identity map and high allocator is reserved.
 * One immutable code page and one read-only scheduling deadline live here. */
#define BROWSER_VDSO_VA 0x1ffff0000UL
static uintptr_t vdso_frame;
static uintptr_t vdso_context;
static unsigned vdso_entries;

value browser_vdso_address(value unit)
{
    (void)unit;
    return Val_long(BROWSER_VDSO_VA);
}

/* Keep direct Linux syscalls, Mirage deadlines and the vDSO on one clock.
 * Converting the absolute count also avoids rounding once per EL1 call. */
uint64_t __wrap_solo5_clock_monotonic(void)
{
    return browser_nanoseconds(browser_ticks(), browser_frequency());
}

static int browser_install_vdso(uint64_t *root)
{
    uint64_t *code = pgt_slot(root, BROWSER_VDSO_VA, 1);
    uint64_t *data = pgt_slot(root, BROWSER_VDSO_VA + 4096, 1);
    if (!code || !data) return 0;
    if (!vdso_frame) {
        vdso_frame = claim_frame_chunk();
        if (!vdso_frame) return 0;
        /* The code and scheduling pages are both readable from EL0. */
        memset((void *)vdso_frame, 0, 8192);
        memcpy((void *)vdso_frame, browser_vdso_bytes, sizeof(browser_vdso_bytes));
        __builtin___clear_cache((char *)vdso_frame, (char *)vdso_frame + sizeof(browser_vdso_bytes));
    }
    uint64_t attrs = PG_PAGE | PG_LEAF_ATTRS | PG_NORMAL | PG_EL0 | PG_RO | PG_PXN;
    *code = vdso_frame | attrs;
    *data = (vdso_frame + 4096) | attrs | PG_UXN;
    return 1;
}

static void browser_clock_slice(struct lx_ctx *ctx)
{
    /* Kykeon schedules cooperatively. A loop polling only time must still
     * enter the kernel and consume its ordinary syscall quantum. */
    if (vdso_context != (uintptr_t)ctx || ++vdso_entries >= 256) {
        vdso_context = (uintptr_t)ctx;
        vdso_entries = 0;
        *(volatile unsigned long *)(vdso_frame + 4096) = browser_ticks() + browser_frequency() / 200;
    }
}
