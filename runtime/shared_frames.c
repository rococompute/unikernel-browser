/* Immutable fork images live in the existing guest frame pool. A table root
 * pins its image until exec/exit destroys that root, including failed forks.
 * Never lend a parent's writable physical frame directly to a child. */
#define SNAP_BUCKETS (1u << 17)
#define SNAP_BATCH 256

struct snap_slab {
    struct snap_slab *next;
    uintptr_t base;
    unsigned used;
    uint64_t occupied[8];
    struct snap_page *pages[512];
};
struct snap_page {
    struct snap_page *next;
    struct snap_slab *slab;
    uint64_t hash;
    unsigned index, refs, bucket;
};
struct snap_batch {
    struct snap_batch *next;
    unsigned count;
    struct snap_page *pages[SNAP_BATCH];
};
struct snap_root {
    struct snap_root *next;
    uintptr_t root;
    struct snap_batch *holds;
};
static struct snap_page *snap_table[SNAP_BUCKETS];
/* Crowded sample buckets fall back to full-page hashes. */
static struct snap_page *snap_full_table[SNAP_BUCKETS];
static unsigned char snap_full_bucket[SNAP_BUCKETS];
static struct snap_slab *snap_slabs;
static struct snap_slab **snap_by_chunk;
static struct snap_root *snap_roots;
static uintptr_t snap_zero;

static uintptr_t snap_address(const struct snap_page *p)
{
    return p->slab->base + 4096UL * p->index;
}

/* Both pages are aligned. Compare a cache line at a time so equal pages
 * do not pay a branch for every byte in the freestanding libc memcmp. */
static int snap_equal(const uint64_t *a, const uint64_t *b)
{
    for (size_t i = 0; i < 512; i += 8) {
        uint64_t different = 0;
        for (size_t j = 0; j < 8; ++j)
            different |= a[i + j] ^ b[i + j];
        if (different) return 0;
    }
    return 1;
}

static uint64_t snap_hash(const uint64_t *data);

static uint64_t snap_sample(const uint64_t *data)
{
    uint64_t hash = 0;
    /* Eight words, evenly spaced from the first to the last. */
    for (size_t i = 0; i < 512; i += 73)
        hash = (hash ^ data[i]) * UINT64_C(1099511628211);
    return hash ^ (hash >> 32);
}

static struct snap_page *snap_intern(const uint64_t *data, uint64_t sample)
{
    unsigned bucket = sample % SNAP_BUCKETS;
    uint64_t hash = sample;
    struct snap_page **head = &snap_table[bucket];
    unsigned probes = 0;
    if (snap_full_bucket[bucket]) {
        hash = snap_hash(data);
        head = &snap_full_table[hash % SNAP_BUCKETS];
    }
    for (struct snap_page *p = *head; p; p = p->next) {
        if (p->hash == hash && snap_equal((const uint64_t *)snap_address(p), data))
            return p;
        ++probes;
    }
    if (!snap_full_bucket[bucket] && probes >= 6) {
        snap_full_bucket[bucket] = 1;
        while (*head) {
            struct snap_page *p = *head;
            *head = p->next;
            p->hash = snap_hash((const uint64_t *)snap_address(p));
            struct snap_page **dest = &snap_full_table[p->hash % SNAP_BUCKETS];
            p->next = *dest;
            *dest = p;
        }
        hash = snap_hash(data);
        head = &snap_full_table[hash % SNAP_BUCKETS];
    }

    struct snap_page *p = malloc(sizeof(*p));
    if (!p) return NULL;
    struct snap_slab *s = snap_slabs;
    while (s && s->used == 512) s = s->next;
    if (!s) {
        if (!snap_by_chunk) {
            snap_by_chunk = calloc((frame_end - frame_begin) / FRAME_CHUNK, sizeof(*snap_by_chunk));
            if (!snap_by_chunk) { free(p); return NULL; }
        }
        s = calloc(1, sizeof(*s));
        if (!s) { free(p); return NULL; }
        s->base = Long_val(browser_frame_alloc(Val_long(FRAME_CHUNK), Val_long(FRAME_CHUNK)));
        if (!s->base) { free(s); free(p); return NULL; }
        snap_by_chunk[(s->base - frame_begin) / FRAME_CHUNK] = s;
        s->next = snap_slabs;
        snap_slabs = s;
    }
    unsigned word = 0;
    while (s->occupied[word] == UINT64_MAX) ++word;
    unsigned bit = __builtin_ctzll(~s->occupied[word]);
    s->occupied[word] |= UINT64_C(1) << bit;
    ++s->used;
    *p = (struct snap_page){.slab=s, .index=64*word+bit, .hash=hash, .bucket=bucket, .next=*head};
    s->pages[p->index] = p;
    memcpy((void *)snap_address(p), data, 4096);
    *head = p;
    return p;
}

static struct snap_batch *snap_hold_space(uintptr_t root)
{
    struct snap_root *r = snap_roots;
    while (r && r->root != root) r = r->next;
    if (!r) {
        r = calloc(1, sizeof(*r));
        if (!r) return NULL;
        r->root = root;
        r->next = snap_roots;
        snap_roots = r;
    }
    if (!r->holds || r->holds->count == SNAP_BATCH) {
        struct snap_batch *b = calloc(1, sizeof(*b));
        if (!b) return NULL;
        b->next = r->holds;
        r->holds = b;
    }
    return r->holds;
}

static void browser_drop_snapshot(uintptr_t root)
{
    struct snap_root **entry = &snap_roots;
    while (*entry && (*entry)->root != root) entry = &(*entry)->next;
    if (!*entry) return;
    struct snap_root *r = *entry;
    *entry = r->next;
    while (r->holds) {
        struct snap_batch *b = r->holds;
        r->holds = b->next;
        for (unsigned i = 0; i < b->count; ++i) {
            struct snap_page *p = b->pages[i];
            if (--p->refs) continue;
            struct snap_page **link = snap_full_bucket[p->bucket] ?
                &snap_full_table[p->hash % SNAP_BUCKETS] : &snap_table[p->bucket];
            while (*link != p) link = &(*link)->next;
            *link = p->next;
            p->slab->occupied[p->index / 64] &= ~(UINT64_C(1) << (p->index % 64));
            p->slab->pages[p->index] = NULL;
            --p->slab->used;
            free(p);
        }
        free(b);
    }
    free(r);
    struct snap_slab **link = &snap_slabs;
    while (*link) {
        struct snap_slab *s = *link;
        if (s->used) { link = &s->next; continue; }
        *link = s->next;
        snap_by_chunk[(s->base - frame_begin) / FRAME_CHUNK] = NULL;
        browser_frame_release(Val_long(s->base), Val_long(FRAME_CHUNK));
        free(s);
    }
}

static uint64_t snap_hash(const uint64_t *data)
{
    /* Independent lanes let the CPU overlap the four multiply chains.
     * The hash selects candidates only; snap_equal verifies the contents. */
    uint64_t lanes[4] = {0};
    for (size_t i = 0; i < 512; i += 4) {
        for (size_t j = 0; j < 4; ++j) {
            lanes[j] = (lanes[j] ^ data[i + j]) * UINT64_C(1099511628211);
        }
    }
    uint64_t hash = lanes[0];
    for (size_t j = 1; j < 4; ++j)
        hash = (hash ^ lanes[j]) * UINT64_C(1099511628211);
    return hash ^ (hash >> 32);
}

/* prior is the immutable backing recorded by the parent. A read-only PTE
 * qualifies for copy-on-write only if that backing still matches it. */
value browser_snapshot_page(value parent, value child, value address, value prior)
{
    uintptr_t page = Long_val(address);
    uint64_t *src = pgt_slot((uint64_t *)Long_val(parent), page, 1);
    if (!src || (*src & 3) != PG_PAGE || !(*src & PG_EL0)) return Val_long(0);
    uintptr_t phys = *src & PG_ADDR_MASK;
    if ((*src & PG_UXN) || ((*src & PG_RO) && phys != (uintptr_t)Long_val(prior)))
        return Val_long(0);
    uint64_t *dst = pgt_slot((uint64_t *)Long_val(child), page, 1);
    if (!dst) return Val_long(-1);
    struct snap_page *p = NULL;
    uint64_t hash = 0;
    int is_zero;
    /* A matching read-only parent PTE names an already interned frame.
     * Acquire a hold for the child before it can outlive the parent. */
    if ((*src & PG_RO) && phys == (uintptr_t)Long_val(prior)) {
        is_zero = phys == snap_zero;
        if (!is_zero) {
            if (!snap_by_chunk || phys < frame_begin || phys >= frame_end) return Val_long(-1);
            struct snap_slab *slab = snap_by_chunk[(phys - frame_begin) / FRAME_CHUNK];
            if (!slab) return Val_long(-1);
            p = slab->pages[(phys - slab->base) / 4096];
            if (!p) return Val_long(-1);
        }
    } else {
        const uint64_t *data = (const uint64_t *)phys;
        hash = snap_sample(data);
        is_zero = 0;
        if (!hash) {
            uint64_t bits = 0;
            for (size_t i = 0; i < 512; ++i) bits |= data[i];
            is_zero = bits == 0;
        }
    }
    uintptr_t frame;
    if (is_zero) {
        if (!snap_zero)
            snap_zero = Long_val(browser_frame_alloc(Val_long(FRAME_CHUNK), Val_long(FRAME_CHUNK)));
        if (!snap_zero) return Val_long(-1);
        frame = snap_zero;
    } else {
        struct snap_batch *batch = snap_hold_space(Long_val(child));
        if (!batch) return Val_long(-1);
        if (!p) p = snap_intern((const uint64_t *)phys, hash);
        if (!p) return Val_long(-1);
        ++p->refs;
        batch->pages[batch->count++] = p;
        frame = snap_address(p);
    }
    *dst = frame | (*src & ~PG_ADDR_MASK) | PG_RO;
    return Val_long(frame);
}

value browser_matches_snapshot(value root, value address, value frame)
{
    uint64_t *slot = pgt_slot((uint64_t *)Long_val(root), Long_val(address), 0);
    return Val_bool(slot && (*slot & (PG_ADDR_MASK | PG_EL0 | PG_RO | 3)) ==
        ((uintptr_t)Long_val(frame) | PG_EL0 | PG_RO | PG_PAGE));
}
