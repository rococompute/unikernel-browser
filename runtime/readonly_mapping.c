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

/* Preserve the source PTE's access and execute permissions on an owned fork
 * frame. Parent tables can contain 2 MiB blocks; pgt_slot splits them. */
value browser_clone_page_attrs(value parent, value child, value address)
{
    if (!Long_val(parent) || !Long_val(child)) return Val_false;
    uintptr_t page = Long_val(address);
    uint64_t *src = pgt_slot((uint64_t *)Long_val(parent), page, 1);
    uint64_t *dst = pgt_slot((uint64_t *)Long_val(child), page, 0);
    if (!src || !dst || (*src & 3) != PG_PAGE || !(*src & PG_EL0) ||
        (*dst & 3) != PG_PAGE || !(*dst & PG_EL0))
        return Val_false;
    *dst = (*dst & PG_ADDR_MASK) | (*src & ~PG_ADDR_MASK);
    return Val_true;
}

value browser_protect_private_page(value root, value address, value frame, value writable)
{
    uint64_t *slot = pgt_slot((uint64_t *)Long_val(root), Long_val(address), 0);
    if (!slot || (*slot & 3) != PG_PAGE || !(*slot & PG_EL0) ||
        (*slot & PG_ADDR_MASK) != (uintptr_t)Long_val(frame))
        return Val_false;
    *slot |= PG_UXN;
    if (Bool_val(writable)) *slot &= ~PG_RO;
    else *slot |= PG_RO;
    return Val_true;
}

value browser_free_frame_chunks(value unit)
{
    (void)unit;
    long free_chunks = 0;
    for (size_t i = 0; i < (frame_end - frame_begin) / FRAME_CHUNK; ++i)
        if (!frame_used[i]) ++free_chunks;
    return Val_long(free_chunks);
}

/* An untouched writable page can use the same immutable zero frame in every
 * fork. A write faults into the normal private-page allocator. */
value browser_snapshot_zero(value parent, value child, value address)
{
    static uintptr_t zero_frame;
    uintptr_t page = Long_val(address);
    uint64_t *src = pgt_slot((uint64_t *)Long_val(parent), page, 1);
    if (!src || (*src & 3) != PG_PAGE || !(*src & PG_EL0))
        return Val_long(0);
    uintptr_t physical = *src & PG_ADDR_MASK;
    if (!zero_frame || physical != zero_frame) {
        if (*src & PG_RO) return Val_long(0);
        const uint64_t *data = (uint64_t *)physical;
        for (size_t i = 0; i < 4096 / sizeof(*data); ++i)
            if (data[i]) return Val_long(0);
    }
    if (!zero_frame) {
        zero_frame = Long_val(browser_frame_alloc(Val_long(FRAME_CHUNK), Val_long(FRAME_CHUNK)));
        if (!zero_frame) return Val_long(-1);
    }
    uint64_t *dst = pgt_slot((uint64_t *)Long_val(child), page, 1);
    if (!dst) return Val_long(-1);
    *dst = zero_frame | (*src & ~PG_ADDR_MASK) | PG_RO;
    return Val_long(zero_frame);
}
