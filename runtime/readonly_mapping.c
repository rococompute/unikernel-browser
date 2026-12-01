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

/* Software bit distinguishing an explicit protection from a CoW fault. */
#define BROWSER_READONLY (UINT64_C(1) << 55)

value browser_explicit_readonly(value root, value address)
{
    uintptr_t addr = Long_val(address);
    if (!Long_val(root) || addr >= (UINT64_C(1) << 40)) return Val_false;
    uint64_t *slot = pgt_slot((uint64_t *)Long_val(root), addr, 0);
    return Val_bool(slot && (*slot & BROWSER_READONLY));
}

value browser_protect_private_pages(value root, value pages, value writable)
{
    uint64_t *table = (uint64_t *)Long_val(root);
    size_t count = Wosize_val(pages);
    for (size_t i = 0; i < count; ++i) {
        value item = Field(pages, i);
        uintptr_t frame = Long_val(Field(item, 1));
        uint64_t *slot = pgt_slot(table, Long_val(Field(Field(pages, i), 0)), 0);
        if (!frame || !slot || (*slot & 3) != PG_PAGE || !(*slot & PG_EL0) ||
            (*slot & PG_ADDR_MASK) != frame)
            return Val_false;
    }
    for (size_t i = 0; i < count; ++i) {
        uint64_t *slot = pgt_slot(table, Long_val(Field(Field(pages, i), 0)), 0);
        *slot |= PG_UXN;
        if (Bool_val(writable)) *slot &= ~(PG_RO | BROWSER_READONLY);
        else *slot |= PG_RO | BROWSER_READONLY;
    }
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

/* The base VFS keeps shared file bytes in its low guest-memory allocator.
 * Map the same backing into a second VA without giving it to the CoW pool. */
value browser_map_shared_page(value root, value address, value backing, value writable)
{
    uintptr_t va = Long_val(address), pa = Long_val(backing);
    if (!Long_val(root) || va < (1ULL << 33) || va >= (1ULL << 40) ||
        pa < lx_lo || pa >= lx_hi || ((pa | va) & 4095)) return Val_false;
    uint64_t *slot = pgt_slot((uint64_t *)Long_val(root), va, 1);
    if (!slot) return Val_false;
    *slot = pa | PG_PAGE | PG_AF | PG_SH | PG_NORMAL | PG_EL0 | PG_PXN | PG_UXN |
        (Bool_val(writable) ? 0 : (PG_RO | BROWSER_READONLY));
    return Val_true;
}
