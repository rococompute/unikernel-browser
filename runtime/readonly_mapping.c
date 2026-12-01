/* Protect a shared file mapping in the calling process's EL0 page table.
 * lx_enter_space flushes translations before returning to the guest. */
value browser_readonly_pages(value vroot, value vaddr, value vlength)
{
    uintptr_t *root = (uintptr_t *)Long_val(vroot);
    uintptr_t addr = Long_val(vaddr), length = Long_val(vlength);
    if (!root || !length || addr % 4096 || length % 4096 ||
        addr < lx_lo || addr >= lx_hi || length > lx_hi - addr)
        return Val_false;

    for (uintptr_t page = addr; page < addr + length; page += 4096) {
        uint64_t *slot = pgt_slot((uint64_t *)root, page, 1);
        if (!slot || (*slot & 3) != PG_PAGE || !(*slot & PG_EL0) ||
            (*slot & PG_ADDR_MASK) != page)
            return Val_false;
    }
    for (uintptr_t page = addr; page < addr + length; page += 4096)
        *pgt_slot((uint64_t *)root, page, 0) |= PG_RO | PG_UXN;
    return Val_true;
}
